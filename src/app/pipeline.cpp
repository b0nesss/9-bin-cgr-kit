#include "cgr/app/pipeline.hpp"

#include "cgr/analysis/report.hpp"
#include "cgr/app/registry.hpp"
#include "cgr/data/data_source.hpp"
#include "cgr/engine/chaos_game.hpp"
#include "cgr/io/exporter.hpp"
#include "cgr/io/svg.hpp"
#include "cgr/surrogate/significance.hpp"

#include <algorithm>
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

// ", 1975-01-17 to 1988-11-06" when the time column holds dates (CsvSource keeps the original text).
std::string span_text(const Dataset& data, const Segment& seg, const std::string& time_col) {
    if (seg.size() == 0) return "";
    auto date = [&](std::size_t i) -> std::string {
        const auto& t = data.records[i].text;
        auto it = t.find(time_col);
        if (it == t.end() || it->second.size() < 10 || it->second[4] != '-') return "";
        return it->second.substr(0, 10);
    };
    auto a = date(seg.begin), b = date(seg.end - 1);
    return a.empty() || b.empty() ? "" : std::format(", {} to {}", a, b);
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

    const std::string time_col = config_.section("data").get("time", "time");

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
    bool want_svg = false;
    for (const auto& e : (out_s.has("exporters") ? out_s.get_list("exporters") : std::vector<std::string>{"csv", "bmp"})) {
        exporters.push_back(reg.exporters.create(e, out_s));
        want_svg = want_svg || e == "svg";
    }
    PcPlotStyle ratio_style;   // for the observed/expected figures (same axis names as the PC plots)
    ratio_style.x_label = out_s.get("x_label", "");
    ratio_style.y_label = out_s.get("y_label", "");
    if (out_s.has("x_levels")) ratio_style.x_levels = out_s.get_list("x_levels");
    if (out_s.has("y_levels")) ratio_style.y_levels = out_s.get_list("y_levels");
    const std::string plot_title = out_s.get("title", "PC plot");

    // the whole sequence is always analysed ("all"), then each segment if there are several
    std::vector<Segment> to_analyse{Segment{0, seq.size(), "all"}};
    if (res.segments.size() > 1) to_analyse.insert(to_analyse.end(), res.segments.begin(), res.segments.end());
    for (const auto& seg : to_analyse) {
        SymbolSequence part = seq.slice(seg.begin, seg.end);
        sum << std::format("\n--- Segment {} (records {}..{}, n={}{}) ---\n", seg.label, seg.begin, seg.end - 1, seg.size(),
                           span_text(data, seg, time_col));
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
            if (want_svg) {
                std::vector<double> ratio(pa.cells(), 0.0), expected(pa.cells(), 0.0);
                for (const auto& st : rep.all()) { ratio[st.index] = st.ratio; expected[st.index] = st.expected_count; }
                PcPlotStyle rs = ratio_style;
                rs.title = std::format("{}, order {}{}: observed / expected", plot_title, order,
                                       seg.label == "all" ? "" : ", segment " + seg.label);
                rs.subtitle = "red = more often than if events were independent, blue = less often, grey = as expected";
                res.files.push_back(write_ratio_svg(pa, ratio, expected,
                                                    out / "arrays" / std::format("{}_order{}_obs_exp", seg.label, order), rs,
                                                    min_expected));
            }
            auto rp = out / "reports" / std::format("{}_order{}_patterns.csv", seg.label, order);
            write_report_csv(rep.all(), rp);
            res.files.push_back(rp);
            print_table(sum, "most frequent", rep.most_frequent(top));
            print_table(sum, "least frequent (non-empty)", rep.least_frequent(top));
            auto forb = rep.forbidden(min_expected);
            // Multiple testing: with many boxes, some are empty by luck. Expected number of boxes that are
            // empty although expected >= min_expected times = sum of P(empty) = exp(-expected) over those boxes.
            double chance_empty = 0;
            for (const auto& st : rep.all())
                if (st.expected_count >= min_expected) chance_empty += st.p_if_empty;
            sum << std::format("  forbidden boxes: {} empty in total, {} of them expected >= {} times "
                               "(about {:.1f} such boxes would be empty by chance alone)\n",
                               pa.empty_cells(), forb.size(), min_expected, chance_empty);
            if (!forb.empty()) {
                std::vector<PatternStat> head(forb.begin(), forb.begin() + std::min(top, forb.size()));
                print_table(sum, "most surprising empty boxes", head);
            }
        }
    }

    // ---- chaos-game points for the full sequence ----
    if (an.get_bool("points", true) && true) {
        GridIFS ifs(grid);
        PointCloud pts = ChaosGame().play(ifs, seq);
        auto pc = out / "points.csv";
        write_points_csv(pts, pc);
        res.files.push_back(pc);
        auto pb = out / "points.bmp";
        write_points_bmp(pts, pb, out_s.get_size("image_size", 512));
        res.files.push_back(pb);
        auto pp = out / "points.png";
        write_points_png(pts, pp, out_s.get_size("image_size", 512));
        res.files.push_back(pp);
    }

    // ---- compare segments ----
    if (res.segments.size() > 1) {
        const auto& cs = config_.section_or_empty("compare");
        auto measure = reg.measures.create(cs.get("measure", "proximity_index"), cs);
        std::vector<std::size_t> cmp_orders = cs.has("orders") ? cs.get_sizes("orders")
                                              : std::vector<std::size_t>{cs.get_size("order", orders.front())};
        std::vector<std::string> labels;
        for (const auto& seg : res.segments) labels.push_back(seg.label);
        const std::string ref = cs.get("reference", "last");
        std::size_t r = ref == "first" ? 0 : res.segments.size() - 1;
        for (std::size_t i = 0; i < labels.size(); ++i) if (labels[i] == ref) r = i;

        // Chance level: the PI two sequences of these lengths reach with NO real difference, i.e. both drawn
        // at random with the symbol frequencies of the whole sequence. A segment only differs from the
        // reference if its PI is clearly above this.
        const std::size_t chance_runs = cs.get_size("chance_runs", 20);
        WeightedSurrogate pooled = WeightedSurrogate::matching(seq);
        Rng chance_rng(cs.get_size("seed", 7));
        std::vector<std::vector<double>> chance;   // [order][segment]

        std::vector<std::vector<double>> vs_ref;   // [order][segment]
        for (std::size_t order : cmp_orders) {
            std::vector<PatternArray> arrays;
            for (const auto& seg : res.segments)
                arrays.push_back(PatternArray::from_symbols(seq.slice(seg.begin, seg.end), grid, order));
            auto m = similarity_matrix(arrays, *measure);
            auto mp = out / "compare" / std::format("{}_order{}.csv", measure->name(), order);
            write_matrix_csv(m, labels, mp);
            res.files.push_back(mp);
            vs_ref.push_back(m[r]);
            std::vector<double> ch(labels.size(), 0.0);
            if (chance_runs > 0)
                for (std::size_t i = 0; i < labels.size(); ++i) {
                    if (i == r) continue;
                    double s = 0;
                    for (std::size_t j = 0; j < chance_runs; ++j)
                        s += measure->compare(
                            PatternArray::from_symbols(pooled.generate(res.segments[i].size(), chance_rng), grid, order),
                            PatternArray::from_symbols(pooled.generate(res.segments[r].size(), chance_rng), grid, order));
                    ch[i] = s / static_cast<double>(chance_runs);
                }
            chance.push_back(std::move(ch));
        }
        sum << std::format("\n=== {} of every segment vs {} (lower = more similar) ===\n", measure->name(), labels[r]);
        if (chance_runs > 0)
            sum << std::format("  (in brackets: chance level = mean over {} pairs of random sequences with the same lengths and the\n"
                               "   overall symbol frequencies; a value near its chance level is NOT evidence of a difference)\n",
                               chance_runs);
        sum << std::format("  {:>7} {:>7}", "segment", "n");
        for (std::size_t order : cmp_orders) sum << std::format(" {:>17}", std::format("order {}", order));
        sum << '\n';
        for (std::size_t i = 0; i < labels.size(); ++i) {
            if (i == r) continue;
            sum << std::format("  {:>7} {:>7}", labels[i], res.segments[i].size());
            for (std::size_t o = 0; o < vs_ref.size(); ++o)
                sum << (chance_runs > 0 ? std::format(" {:>8.2f} ({:>6.2f})", vs_ref[o][i], chance[o][i])
                                        : std::format(" {:>17.2f}", vs_ref[o][i]));
            sum << '\n';
        }
        {   // same table as CSV
            auto tp = out / "compare" / std::format("{}_vs_{}.csv", measure->name(), labels[r]);
            std::ofstream f(tp);
            f << "segment,n";
            for (std::size_t order : cmp_orders) f << std::format(",order{0},order{0}_chance", order);
            f << '\n';
            for (std::size_t i = 0; i < labels.size(); ++i) {
                if (i == r) continue;
                f << labels[i] << ',' << res.segments[i].size();
                for (std::size_t o = 0; o < vs_ref.size(); ++o) f << std::format(",{:.4f},{:.4f}", vs_ref[o][i], chance[o][i]);
                f << '\n';
            }
            res.files.push_back(tp);
        }
        // chart: one line per order, x = the other segments in time order
        if (cmp_orders.size() <= 8) {
            LineChart ch;
            ch.title = std::format("How similar is each segment to {}?", labels[r]);
            std::string mname = measure->name();
            std::replace(mname.begin(), mname.end(), '_', ' ');
            ch.subtitle = std::format("{} between PC plots{}, one line per order", mname,
                                      mname == "proximity index" ? " (0 = identical, 100 = no overlap)" : "");
            ch.x_label = "segment (in time order)";
            ch.y_label = mname;
            for (std::size_t i = 0; i < labels.size(); ++i)
                if (i != r) { ch.x.push_back(static_cast<double>(ch.x.size())); ch.x_ticks.push_back(labels[i]); }
            for (std::size_t o = 0; o < cmp_orders.size(); ++o) {
                LineSeries ls{std::format("order {}", cmp_orders[o]), {}, false, static_cast<int>(o)};
                for (std::size_t i = 0; i < labels.size(); ++i) if (i != r) ls.y.push_back(vs_ref[o][i]);
                ch.series.push_back(std::move(ls));
            }
            if (chance_runs > 0) {
                for (std::size_t o = 0; o < cmp_orders.size(); ++o) {
                    LineSeries ls{std::format("order {} chance", cmp_orders[o]), {}, true, static_cast<int>(o), false, false};
                    for (std::size_t i = 0; i < labels.size(); ++i) if (i != r) ls.y.push_back(chance[o][i]);
                    ch.series.push_back(std::move(ls));
                }
                ch.note = "Dashed: chance level for each segment's length (no real difference). Only the gap above it is evidence.";
            }
            if (measure->name() == "proximity_index") ch.y_max = 100.0;
            auto cp = out / "compare" / std::format("{}_vs_{}.svg", measure->name(), labels[r]);
            write_line_svg(ch, cp);
            res.files.push_back(cp);
        }
    }

    // ---- surrogate tests on the full sequence ----
    const auto& ss = config_.section_or_empty("surrogate");
    auto types = ss.get_list("types");
    if (!types.empty()) {
        const std::size_t runs = ss.get_size("runs", 100);
        const auto sur_orders = ss.has("orders") ? ss.get_sizes("orders")
                                                 : std::vector<std::size_t>{ss.get_size("order", orders.front())};
        Rng rng(ss.get_size("seed", 42));
        ProximityIndex pi;
        for (std::size_t order : sur_orders) {
            sum << std::format("\n=== Surrogate tests (order {}, {} runs, measure proximity_index) ===\n", order, runs);
            for (const auto& t : types) {
                if (t == "markov1" && order < 3) {
                    sum << "  markov1: skipped at order < 3 (it keeps pair statistics, so it cannot test pairs)\n";
                    continue;
                }
                auto gen = reg.surrogates.create(t, ss, seq);
                auto r = surrogate_test(seq, *gen, grid, order, runs, pi, rng);
                auto p = out / "surrogate" / std::format("{}_order{}.csv", t, order);
                write_significance_csv(r, AddressCodec(grid, order), p);
                res.files.push_back(p);
                std::size_t high = 0, low = 0;
                for (const auto& b : r.boxes) { high += b.p_high <= 0.01; low += b.p_low <= 0.01; }
                sum << std::format("  {:>9}: real-vs-fake PI {:.3f} +/- {:.3f}; fake-vs-fake PI {:.3f} +/- {:.3f}; "
                                   "{} boxes preferred, {} avoided (p <= 0.01; about {:.1f} each expected by chance)\n",
                                   t, r.data_vs_surrogate_mean, r.data_vs_surrogate_sd, r.surrogate_vs_surrogate_mean,
                                   r.surrogate_vs_surrogate_sd, high, low, 0.01 * static_cast<double>(r.boxes.size()));
            }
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
