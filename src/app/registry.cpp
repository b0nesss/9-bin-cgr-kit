#include "cgr/app/registry.hpp"

#include <algorithm>

namespace cgr {

namespace {

std::string field_of(const ConfigSection& s) {
    if (s.has("field")) return s.get("field");
    // default: the part after "attribute." in the section name
    const auto& n = s.name();
    auto dot = n.find('.');
    if (dot == std::string::npos) throw CgrError("config [" + n + "]: set 'field'");
    return n.substr(dot + 1);
}

void register_builtins(Registry& r) {
    // ---- binners ----
    r.binners.add("equal_width", [](const ConfigSection& s) -> std::unique_ptr<Binner> {
        const auto levels = s.get_size("levels");
        if (s.has("min") && s.has("max"))
            return std::make_unique<EqualWidthBinner>(levels, s.get_double("min"), s.get_double("max"));
        return std::make_unique<EqualWidthBinner>(levels);
    });
    r.binners.add("quantile", [](const ConfigSection& s) -> std::unique_ptr<Binner> {
        return std::make_unique<QuantileBinner>(s.get_size("levels"));
    });
    r.binners.add("thresholds", [](const ConfigSection& s) -> std::unique_ptr<Binner> {
        return std::make_unique<ThresholdBinner>(s.get_doubles("edges"));
    });

    // ---- attributes ----
    r.attributes.add("numeric", [&r](const ConfigSection& s) -> std::unique_ptr<AttributeCoder> {
        return std::make_unique<NumericAttribute>(field_of(s), r.binners.create(s.get("binner", "quantile"), s));
    });
    r.attributes.add("category", [](const ConfigSection& s) -> std::unique_ptr<AttributeCoder> {
        auto cats = s.get_list("categories");
        std::optional<std::size_t> fallback;
        if (s.has("fallback")) {
            auto it = std::find(cats.begin(), cats.end(), s.get("fallback"));
            if (it == cats.end()) throw CgrError("config [" + s.name() + "]: fallback must be one of the categories");
            fallback = static_cast<std::size_t>(it - cats.begin());
        }
        return std::make_unique<CategoryAttribute>(field_of(s), cats, fallback);
    });

    // ---- segmenters ----
    r.segmenters.add("none", [](const ConfigSection&) -> std::unique_ptr<Segmenter> {
        return std::make_unique<NoSegmenter>();
    });
    r.segmenters.add("event", [](const ConfigSection& s) -> std::unique_ptr<Segmenter> {
        double merge = s.get_double("merge_window", 0.0) + 86400.0 * s.get_double("merge_days", 0.0);
        return std::make_unique<EventSegmenter>(s.get("field"), s.get_double("threshold"), merge, s.get("merge_if_same", ""));
    });
    // cuts = 1988-11-06T13:03:19Z, 1997-02-27T21:08:02Z, ...   (dates/times, or plain numbers)
    r.segmenters.add("cuts", [](const ConfigSection& s) -> std::unique_ptr<Segmenter> {
        std::vector<double> cuts;
        for (const auto& t : s.get_list("cuts")) {
            if (auto v = parse_iso_time(t)) cuts.push_back(*v);
            else cuts.push_back(std::stod(t));
        }
        return std::make_unique<CutSegmenter>(std::move(cuts));
    });
    r.segmenters.add("count", [](const ConfigSection& s) -> std::unique_ptr<Segmenter> {
        return std::make_unique<CountSegmenter>(s.get_size("size"));
    });
    r.segmenters.add("time", [](const ConfigSection& s) -> std::unique_ptr<Segmenter> {
        double w = s.get_double("width", 0.0) + 86400.0 * s.get_double("width_days", 0.0);
        return std::make_unique<TimeWindowSegmenter>(w);
    });

    // ---- similarity measures ----
    r.measures.add("proximity_index", [](const ConfigSection&) -> std::unique_ptr<SimilarityMeasure> {
        return std::make_unique<ProximityIndex>();
    });
    r.measures.add("euclidean", [](const ConfigSection&) -> std::unique_ptr<SimilarityMeasure> {
        return std::make_unique<EuclideanDistance>();
    });
    r.measures.add("hellinger", [](const ConfigSection&) -> std::unique_ptr<SimilarityMeasure> {
        return std::make_unique<HellingerDistance>();
    });

    // ---- exporters ----
    r.exporters.add("csv", [](const ConfigSection&) -> std::unique_ptr<Exporter> { return std::make_unique<CsvExporter>(); });
    r.exporters.add("bmp", [](const ConfigSection& s) -> std::unique_ptr<Exporter> {
        return std::make_unique<BmpExporter>(s.get_size("image_size", 512));
    });
    r.exporters.add("png", [](const ConfigSection& s) -> std::unique_ptr<Exporter> {
        return std::make_unique<PngExporter>(s.get_size("image_size", 512));
    });
    // svg options (all optional, in [output]): title, x_label, y_label, x_levels, y_levels
    r.exporters.add("svg", [](const ConfigSection& s) -> std::unique_ptr<Exporter> {
        PcPlotStyle st;
        st.title = s.get("title", "");
        st.x_label = s.get("x_label", "");
        st.y_label = s.get("y_label", "");
        if (s.has("x_levels")) st.x_levels = s.get_list("x_levels");
        if (s.has("y_levels")) st.y_levels = s.get_list("y_levels");
        return std::make_unique<SvgExporter>(std::move(st));
    });

    // ---- surrogates (get the real sequence as context) ----
    r.surrogates.add("uniform", [](const ConfigSection&, const SymbolSequence& ref) -> std::unique_ptr<SurrogateGenerator> {
        return std::make_unique<UniformSurrogate>(ref.alphabet);
    });
    r.surrogates.add("weighted", [](const ConfigSection&, const SymbolSequence& ref) -> std::unique_ptr<SurrogateGenerator> {
        return std::make_unique<WeightedSurrogate>(WeightedSurrogate::matching(ref));
    });
    r.surrogates.add("shuffle", [](const ConfigSection&, const SymbolSequence& ref) -> std::unique_ptr<SurrogateGenerator> {
        return std::make_unique<ShuffleSurrogate>(ref);
    });
    r.surrogates.add("markov1", [](const ConfigSection&, const SymbolSequence& ref) -> std::unique_ptr<SurrogateGenerator> {
        return std::make_unique<MarkovSurrogate>(ref);
    });
    r.surrogates.add("periodic", [](const ConfigSection& s, const SymbolSequence& ref) -> std::unique_ptr<SurrogateGenerator> {
        std::vector<Symbol> cycle;
        for (auto v : s.get_sizes("cycle")) cycle.push_back(static_cast<Symbol>(v));
        if (cycle.empty()) for (std::size_t i = 1; i <= ref.alphabet; ++i) cycle.push_back(static_cast<Symbol>(i));
        return std::make_unique<PeriodicSurrogate>(cycle, ref.alphabet);
    });
}

} // namespace

Registry& Registry::instance() {
    static Registry r;
    static const bool initialised = (register_builtins(r), true);
    (void)initialised;
    return r;
}

} // namespace cgr
