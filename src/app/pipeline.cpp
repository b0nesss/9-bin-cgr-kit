#include "cgr/app/pipeline.hpp"

#include "cgr/analysis/report.hpp"
#include "cgr/app/registry.hpp"
#include "cgr/data/data_source.hpp"
#include "cgr/engine/chaos_game.hpp"
#include "cgr/io/exporter.hpp"
#include "cgr/surrogate/significance.hpp"

#include <format>
#include <fstream>
#include <sstream>

namespace cgr {

namespace {

Dataset load_data(const Config& cfg) {
    const auto& s = cfg.section("data");
    std::filesystem::path file = s.get("file");
    if (file.is_relative()) file = (cfg.base_dir() / file).lexically_normal();
    CsvOptions opt;
    opt.time_column = s.get("time", "time");
    std::string delim = s.get("delimiter", ",");
    opt.delimiter = delim == "tab" ? '\t' : delim.empty() ? ',' : delim.front();
    Dataset data = CsvSource(file, opt).load();
    // filters: min.<field> = value, max.<field> = value
    for (const auto& [key, value] : s.values()) {
        bool is_min = key.starts_with("min."), is_max = key.starts_with("max.");
        if (!is_min && !is_max) continue;
        const std::string field = key.substr(4);
        const double limit = s.get_double(key);
        data = data.filter([&](const Record& r) {
            auto v = r.try_number(field);
            return v && (is_min ? *v >= limit : *v <= limit);
        });
    }
    return data;
}

std::unique_ptr<ProductEncoder> build_encoder(const Config& cfg) {
    const auto& enc = cfg.section("encoding");
    auto names = enc.get_list("attributes");
    if (names.empty()) throw CgrError("config [encoding]: list at least one attribute");
    auto encoder = std::make_unique<ProductEncoder>();
    for (const auto& n : names) {
        const auto& sec = cfg.section("attribute." + n);
        encoder->add(Registry::instance().attributes.create(sec.get("type", "numeric"), sec));
    }
    return encoder;
}

void print_table(std::ostream& os, const std::string& title, const std::vector<PatternStat>& v) {
    os << "  " << title << "\n";
    os << std::format("    {:>10} {:>10} {:>9} {:>9} {:>9}\n", "address", "pattern", "count", "percent", "obs/exp");
    for (const auto& s : v)
        os << std::format("    {:>10} {:>10} {:>9} {:>8.3f}% {:>9.2f}\n", s.address, s.pattern, s.count, s.percent, s.ratio);
}

} // namespace

PipelineResult Pipeline::run(std::ostream* log) const {
    auto say = [&](const std::string& m) { if (log) *log << m << std::flush; };
    auto& reg = Registry::instance();
    PipelineResult res;
    std::ostringstream sum;

    // ---- output folder ----
    const auto& out_s = config_.section_or_empty("output");
    std::filesystem::path out = out_s.get("dir", "results");
    if (out.is_relative()) out = (config_.base_dir() / out).lexically_normal();
    std::filesystem::create_directories(out);
    res.output_dir = out;

    // ---- data + encoding ----
    say("Loading data...\n");
    Dataset data = load_data(config_);
    if (data.empty()) throw CgrError("no records left after loading/filtering");
    res.records = data.size();

    const auto& g = config_.section("grid");
    if (g.has("d") && g.get_size("d") != 2)
        throw CgrError("[grid] d: this toolkit works on the 2D square only; remove 'd' or set d = 2");
    GridSpec grid(g.get_size("k"));
    auto encoder = build_encoder(config_);
    encoder->fit(data);
    if (encoder->alphabet() > grid.bins())
        throw CgrError(std::format("encoding produces {} symbols but grid k={} has only {} bins",
                                   encoder->alphabet(), grid.k(), grid.bins()));
    SymbolSequence seq = encoder->encode_all(data);
    seq.alphabet = encoder->alphabet();
    res.alphabet = seq.alphabet;

    sum << "CGR analysis summary\n====================\n";
    sum << std::format("Records: {}\nGrid: k={} ({}x{} square, {} bins)\nEncoding: {}\n", data.size(), grid.k(), grid.k(), grid.k(),
                       grid.bins(), encoder->describe());
    if (seq.alphabet < grid.bins())
        sum << std::format("Note: only {} of {} bins are used; the rest stay empty by design.\n", seq.alphabet, grid.bins());
    if (!encoder->axis_aligned(grid.k()))
        sum << "Note: attributes are not one-per-axis, so picture axes do not each represent one attribute.\n";
    auto freqs = seq.frequencies();
    sum << "Symbol frequencies:";
    for (std::size_t i = 0; i < freqs.size(); ++i) sum << std::format(" {}={:.2f}%", i + 1, 100 * freqs[i]);
    sum << "\n";

    {   // sequence file
        auto p = out / "sequence.csv";
        std::ofstream f(p);
        f << "time,symbol\n";
        for (std::size_t i = 0; i < seq.size(); ++i) f << std::format("{:.3f},{}\n", data.records[i].time, seq.symbols[i]);
        res.files.push_back(p);
    }

    // ---- segments ----
    const auto& seg_s = config_.section_or_empty("segment");
    auto segmenter = reg.segmenters.create(seg_s.get("type", "none"), seg_s);
    res.segments = segmenter->segment(data);
    sum << std::format("Segmentation: {} -> {} segment(s)\n", segmenter->name(), res.segments.size());

    // ---- analysis ----
    const auto& an = config_.section_or_empty("analysis");
    auto orders = an.has("orders") ? an.get_sizes("orders") : std::vector<std::size_t>{2, 3};
    const std::size_t top = an.get_size("top", 10);
    const double min_expected = an.get_double("min_expected", 5.0);
    std::vector<std::unique_ptr<Exporter>> exporters;
    for (const auto& e : (out_s.has("exporters") ? out_s.get_list("exporters") : std::vector<std::string>{"csv", "bmp"}))
        exporters.push_back(reg.exporters.create(e, out_s));

    for (const auto& seg : res.segments) {
        SymbolSequence part = seq.slice(seg.begin, seg.end);
        sum << std::format("\n--- Segment {} (records {}..{}, n={}) ---\n", seg.label, seg.begin, seg.end - 1, seg.size());
        for (std::size_t order : orders) {
            if (part.size() < order) { sum << std::format("  order {}: too few records\n", order); continue; }
            PatternArray pa = PatternArray::from_symbols(part, grid, order);
            const double per_box = static_cast<double>(pa.total()) / static_cast<double>(pa.cells());
            sum << std::format("  order {}: {} boxes, {:.1f} patterns per box on average{}\n", order, pa.cells(), per_box,
                               per_box < 5 ? "  (LOW: empty boxes may be chance)" : "");
            const auto stem = out / "arrays" / std::format("{}_order{}", seg.label, order);
            for (const auto& ex : exporters) {
                try { res.files.push_back(ex->write(pa, stem)); }
                catch (const CgrError& e) { sum << "  (" << ex->name() << " skipped: " << e.what() << ")\n"; }
            }
            PatternReport rep(pa, part.frequencies());
            auto rp = out / "reports" / std::format("{}_order{}_patterns.csv", seg.label, order);
            write_report_csv(rep.all(), rp);
            res.files.push_back(rp);
            print_table(sum, "most frequent", rep.most_frequent(top));
            print_table(sum, "least frequent (non-empty)", rep.least_frequent(top));
            auto forb = rep.forbidden(min_expected);
            sum << std::format("  forbidden boxes: {} empty in total, {} of them expected >= {} times\n",
                               pa.empty_cells(), forb.size(), min_expected);
            if (!forb.empty()) {
                std::vector<PatternStat> head(forb.begin(), forb.begin() + std::min(top, forb.size()));
                print_table(sum, "most surprising empty boxes", head);
            }
        }
    }

    // ---- chaos-game points for the full sequence ----
    if (an.get_bool("points", true) && grid.d() >= 2 && grid.d() <= 3) {
        GridIFS ifs(grid);
        PointCloud pts = ChaosGame().play(ifs, seq);
        auto pc = out / "points.csv";
        write_points_csv(pts, pc);
        res.files.push_back(pc);
        auto pb = out / "points.bmp";
        write_points_bmp(pts, pb, out_s.get_size("image_size", 512));
        res.files.push_back(pb);
    }

    // ---- compare segments ----
    if (res.segments.size() > 1) {
        const auto& cs = config_.section_or_empty("compare");
        auto measure = reg.measures.create(cs.get("measure", "proximity_index"), cs);
        const std::size_t order = cs.get_size("order", orders.front());
        std::vector<PatternArray> arrays;
        std::vector<std::string> labels;
        for (const auto& seg : res.segments) {
            arrays.push_back(PatternArray::from_symbols(seq.slice(seg.begin, seg.end), grid, order));
            labels.push_back(seg.label);
        }
        auto m = similarity_matrix(arrays, *measure);
        auto mp = out / "compare" / std::format("{}_order{}.csv", measure->name(), order);
        write_matrix_csv(m, labels, mp);
        res.files.push_back(mp);
        std::string ref = cs.get("reference", "last");
        std::size_t r = ref == "first" ? 0 : res.segments.size() - 1;
        for (std::size_t i = 0; i < labels.size(); ++i) if (labels[i] == ref) r = i;
        sum << std::format("\n=== {} (order {}) of every segment vs {} ===\n", measure->name(), order, labels[r]);
        for (std::size_t i = 0; i < labels.size(); ++i)
            if (i != r) sum << std::format("  {:>6}: {:.3f}  (n={})\n", labels[i], m[r][i], res.segments[i].size());
    }

    // ---- surrogate tests on the full sequence ----
    const auto& ss = config_.section_or_empty("surrogate");
    auto types = ss.get_list("types");
    if (!types.empty()) {
        const std::size_t runs = ss.get_size("runs", 100), order = ss.get_size("order", orders.front());
        Rng rng(ss.get_size("seed", 42));
        ProximityIndex pi;
        sum << std::format("\n=== Surrogate tests (order {}, {} runs, measure proximity_index) ===\n", order, runs);
        for (const auto& t : types) {
            if (t == "markov1" && order < 3)
                sum << "  note: markov1 keeps pair statistics, so it is only informative at order >= 3\n";
            auto gen = reg.surrogates.create(t, ss, seq);
            auto r = surrogate_test(seq, *gen, grid, order, runs, pi, rng);
            auto p = out / "surrogate" / std::format("{}_order{}.csv", t, order);
            write_significance_csv(r, AddressCodec(grid, order), p);
            res.files.push_back(p);
            std::size_t high = 0, low = 0;
            for (const auto& b : r.boxes) { high += b.p_high <= 0.01; low += b.p_low <= 0.01; }
            sum << std::format("  {:>9}: real-vs-fake PI {:.3f} +/- {:.3f}; fake-vs-fake PI {:.3f} +/- {:.3f}; "
                               "{} boxes preferred, {} avoided (p <= 0.01)\n",
                               t, r.data_vs_surrogate_mean, r.data_vs_surrogate_sd, r.surrogate_vs_surrogate_mean,
                               r.surrogate_vs_surrogate_sd, high, low);
        }
        sum << "  (If real-vs-fake is clearly larger than fake-vs-fake, the data has structure that this kind of\n"
               "   surrogate does not reproduce.)\n";
    }

    res.summary = sum.str();
    auto sp = out / "summary.txt";
    std::ofstream(sp) << res.summary;
    res.files.push_back(sp);
    say(res.summary);
    return res;
}

} // namespace cgr
