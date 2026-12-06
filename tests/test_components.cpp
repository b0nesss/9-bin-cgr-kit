#include "test_framework.hpp"
#include "cgr/cgr.hpp"

#include <filesystem>
#include <fstream>

using namespace cgr;

TEST_CASE("binners: thresholds use inclusive upper edges like '0 < d <= 10'") {
    ThresholdBinner b({10, 20, 30});
    CHECK_EQ(b.levels(), 4u);
    CHECK_EQ(b.assign(5), 0u);
    CHECK_EQ(b.assign(10), 0u);
    CHECK_EQ(b.assign(10.5), 1u);
    CHECK_EQ(b.assign(30), 2u);
    CHECK_EQ(b.assign(31), 3u);
    CHECK_THROWS(ThresholdBinner({3, 1}));
}

TEST_CASE("binners: equal width and quantile") {
    std::vector<double> v;
    for (int i = 0; i < 90; ++i) v.push_back(i);
    EqualWidthBinner ew(3);
    ew.fit(v);
    CHECK_EQ(ew.assign(0), 0u);
    CHECK_EQ(ew.assign(89), 2u);
    CHECK_EQ(ew.assign(1000), 2u);
    QuantileBinner q(3);
    q.fit(v);
    std::vector<int> counts(3, 0);
    for (double x : v) ++counts[q.assign(x)];
    CHECK(counts[0] >= 29 && counts[0] <= 31);
    CHECK(counts[2] >= 29 && counts[2] <= 31);
    QuantileBinner unfit(2);
    CHECK_THROWS(unfit.assign(1.0));
}

TEST_CASE("encoders: product encoder lines attributes up with axes") {
    Dataset ds;
    for (int i = 0; i < 9; ++i) {
        Record r;
        r.time = i;
        r.numeric["depth"] = (i % 3) * 10.0 + 5;   // levels 0,1,2
        r.numeric["mag"] = (i / 3) * 1.0 + 4.0;     // levels 0,1,2
        ds.records.push_back(r);
    }
    ProductEncoder enc;
    enc.add(std::make_unique<NumericAttribute>("depth", std::make_unique<ThresholdBinner>(std::vector<double>{10, 20})));
    enc.add(std::make_unique<NumericAttribute>("mag", std::make_unique<ThresholdBinner>(std::vector<double>{4.5, 5.5})));
    enc.fit(ds);
    CHECK_EQ(enc.alphabet(), 9u);
    CHECK(enc.axis_aligned(3));
    auto seq = enc.encode_all(ds);
    // record 5: depth level 2 (x), mag level 1 (y) -> label 1 + 2 + 3*1 = 6
    CHECK_EQ(seq.symbols[5], 6u);
    GridSpec g(3);
    auto cell = g.cell_of(seq.symbols[5]);
    CHECK_EQ(cell[0], 2u);
    CHECK_EQ(cell[1], 1u);
}

TEST_CASE("encoders: category and function encoders") {
    Record r;
    r.text["zone"] = "NEH";
    r.numeric["lat"] = 27.0;
    CategoryAttribute ca("zone", {"CIR", "NH", "NEH", "BA"});
    CHECK_EQ(ca.level(r), 2u);
    Record bad;
    bad.text["zone"] = "XYZ";
    CHECK_THROWS(ca.level(bad));
    CategoryAttribute withfb("zone", {"A", "OTHER"}, 1);
    CHECK_EQ(withfb.level(bad), 1u);
    FunctionEncoder fe(4, [](const Record& rec) { return rec.number("lat") > 25 ? Symbol{3} : Symbol{1}; });
    CHECK_EQ(fe.encode(r), 3u);
}

TEST_CASE("surrogates: generators keep their promises") {
    Rng rng(2);
    SymbolSequence ref{4, {}};
    for (int i = 0; i < 4000; ++i) ref.symbols.push_back(i % 10 < 7 ? 4 : static_cast<Symbol>(1 + i % 3));
    auto sh = ShuffleSurrogate(ref).generate(ref.size(), rng);
    CHECK((sh.frequencies() == ref.frequencies()));
    auto w = WeightedSurrogate::matching(ref).generate(20000, rng);
    CHECK_NEAR(w.frequencies()[3], ref.frequencies()[3], 0.02);
    auto mk = MarkovSurrogate(ref).generate(20000, rng);
    mk.validate();
    CHECK_EQ(mk.size(), 20000u);
    auto per = PeriodicSurrogate({1, 2, 3}, 4).generate(7, rng);
    CHECK((per.symbols == std::vector<Symbol>{1, 2, 3, 1, 2, 3, 1}));
}

TEST_CASE("significance: structured data is far from shuffles, random data is not") {
    Rng rng(4);
    GridSpec g(2);
    SymbolSequence structured{4, {}};
    for (int i = 0; i < 5000; ++i) structured.symbols.push_back(static_cast<Symbol>(1 + (i / 5) % 4)); // runs of 5
    auto r1 = surrogate_test(structured, ShuffleSurrogate(structured), g, 2, 30, ProximityIndex(), rng);
    CHECK(r1.data_vs_surrogate_mean > 5 * r1.surrogate_vs_surrogate_mean);
    auto random = UniformSurrogate(4).generate(5000, rng);
    auto r2 = surrogate_test(random, ShuffleSurrogate(random), g, 2, 30, ProximityIndex(), rng);
    CHECK(r2.data_vs_surrogate_mean < 2.5 * r2.surrogate_vs_surrogate_mean);
}

TEST_CASE("segmenters: event segmenter with merge window") {
    Dataset ds;
    double mags[] = {4, 4, 7.5, 4, 7.2, 4, 4, 7.8, 4};
    double times[] = {0, 1, 2, 3, 4, 50, 60, 70, 80};
    for (int i = 0; i < 9; ++i) { Record r; r.time = times[i]; r.numeric["mag"] = mags[i]; ds.records.push_back(r); }
    auto plain = EventSegmenter("mag", 7.0).segment(ds);
    CHECK_EQ(plain.size(), 4u);
    CHECK_EQ(plain[0].end, 3u);
    auto merged = EventSegmenter("mag", 7.0, 5.0).segment(ds);  // events at t=2 and t=4 are 2 apart -> merged
    CHECK_EQ(merged.size(), 3u);
    CHECK_EQ(merged[0].end, 5u);
    auto cnt = CountSegmenter(4).segment(ds);
    CHECK_EQ(cnt.size(), 3u);
    auto tw = TimeWindowSegmenter(50).segment(ds);
    CHECK_EQ(tw.size(), 2u);
}

TEST_CASE("data: CSV loading with ISO times, quoted cells, sorting and missing values") {
    auto dir = std::filesystem::temp_directory_path() / "cgr_test_csv";
    std::filesystem::create_directories(dir);
    auto f = dir / "q.csv";
    std::ofstream(f) << "time,depth,mag,place\n"
                        "2015-05-12T07:05:19.700Z,15,7.3,\"Kodari, Nepal\"\n"
                        "2015-04-25T06:11:25Z,8.2,7.8,Gorkha\n"
                        "2015-04-26,,4.1,Somewhere\n";
    auto ds = CsvSource(f).load();
    CHECK_EQ(ds.size(), 3u);
    CHECK_EQ(ds.records[0].label("place"), std::string("Gorkha"));
    CHECK_EQ(ds.records[2].label("place"), std::string("Kodari, Nepal"));
    CHECK(!ds.records[1].try_number("depth").has_value());
    CHECK_NEAR(ds.records[2].number("mag"), 7.3, 1e-12);
    CHECK_NEAR(*parse_iso_time("1970-01-02"), 86400.0, 1e-9);
}

TEST_CASE("io: exporters write files for 9-bin and 4-bin arrays") {
    auto dir = std::filesystem::temp_directory_path() / "cgr_test_io";
    std::filesystem::remove_all(dir);
    Rng rng(1);
    auto a2 = PatternArray::from_symbols(UniformSurrogate(9).generate(3000, rng), GridSpec(3), 2);
    auto a4 = PatternArray::from_symbols(UniformSurrogate(4).generate(3000, rng), GridSpec(2), 3);
    for (const Exporter* e : std::initializer_list<const Exporter*>{new CsvExporter, new BmpExporter}) {
        CHECK(std::filesystem::exists(e->write(a2, dir / "a2")));
        CHECK(std::filesystem::exists(e->write(a4, dir / "a4")));
        delete e;
    }
}

TEST_CASE("config + registry: components are created by name") {
    auto cfg = Config::parse("[attribute.depth]\ntype = numeric\nbinner = thresholds\nedges = 10, 20 ; comment\n"
                             "[x]\nflag = yes\n");
    auto& reg = Registry::instance();
    auto attr = reg.attributes.create("numeric", cfg.section("attribute.depth"));
    CHECK_EQ(attr->levels(), 3u);
    CHECK(cfg.section("x").get_bool("flag", false));
    CHECK_THROWS(reg.measures.create("does_not_exist", cfg.section("x")));
    CHECK(reg.surrogates.contains("markov1"));
}

TEST_CASE("config: indented lines continue a long value") {
    auto cfg = Config::parse("[s]\ncuts = 1, 2,\n       3, 4 ; comment\nnext = x\n");
    CHECK_EQ(cfg.section("s").get_sizes("cuts").size(), 4u);
    CHECK_EQ(cfg.section("s").get("next"), std::string("x"));
}

TEST_CASE("segmenters: explicit cuts and same-zone aftershock merging") {
    Dataset ds;
    const double day = 86400;
    // t (days), mag, zone
    struct R { double t, m; const char* z; };
    for (R r : {R{0, 4, "A"}, R{10, 7.5, "A"}, R{20, 4, "B"}, R{50, 7.2, "A"}, R{60, 4, "A"}, R{70, 7.3, "B"}, R{80, 4, "B"}}) {
        Record rec;
        rec.time = r.t * day;
        rec.numeric["mag"] = r.m;
        rec.text["zone"] = r.z;
        ds.records.push_back(rec);
    }
    // any-zone merge within 100 days: all three big events collapse into one cut (the last, t=70)
    CHECK_EQ(EventSegmenter("mag", 7.0, 100 * day).segment(ds).size(), 2u);
    // same-zone merge: 10 (A) and 50 (A) merge; 50 (A) -> 70 (B) does not -> cuts at 50 and 70
    auto same = EventSegmenter("mag", 7.0, 100 * day, "zone").segment(ds);
    CHECK_EQ(same.size(), 3u);
    CHECK_EQ(same[0].end, 4u);
    CHECK_EQ(same[1].end, 6u);
    // explicit cuts (inclusive)
    auto cut = CutSegmenter({10 * day, 70 * day}).segment(ds);
    CHECK_EQ(cut.size(), 3u);
    CHECK_EQ(cut[0].size(), 2u);
    CHECK_EQ(cut[1].size(), 4u);
    CHECK_EQ(cut[2].size(), 1u);
}
