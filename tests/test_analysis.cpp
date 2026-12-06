#include "test_framework.hpp"
#include "cgr/cgr.hpp"

using namespace cgr;

TEST_CASE("address: codec round trips for 4-, 9- and 16-bin squares and orders 1..3") {
    for (std::size_t k : {2, 3, 4}) {
        for (std::size_t order = 1; order <= 3; ++order) {
            AddressCodec codec(GridSpec(k), order);
            bool ok = true;
            for (std::size_t i = 0; i < codec.cells(); ++i) {
                auto addr = codec.address_of(i);
                ok = ok && codec.index_from_address(addr) == i;
                ok = ok && codec.index_from_address(codec.parse(codec.to_string(addr))) == i;
            }
            CHECK(ok);
        }
    }
}

TEST_CASE("address: window (oldest first) is the address reversed") {
    AddressCodec codec(GridSpec(2), 3);
    std::vector<Symbol> window{4, 1, 2};
    CHECK_EQ(codec.address_string(codec.index_from_window(window)), std::string("214"));
    auto pat = codec.pattern_of(codec.index_from_window(window));
    CHECK((pat == window));
}

TEST_CASE("pattern array: symbol counting equals geometric point counting") {
    Rng rng(7);
    for (std::size_t k : {2, 3}) {
        GridSpec grid(k);
        auto seq = UniformSurrogate(grid.bins()).generate(3000, rng);
        auto pts = ChaosGame().play(GridIFS(grid), seq);
        for (std::size_t order = 1; order <= 3; ++order) {
            auto a = PatternArray::from_symbols(seq, grid, order);
            auto b = PatternArray::from_points(pts, grid, order);
            CHECK_EQ(a.total(), b.total());
            CHECK((a.counts() == b.counts()));
        }
    }
}

TEST_CASE("pattern array: counts, percentages, coarsen") {
    SymbolSequence seq{4, {4, 1, 2, 1, 1, 3, 4, 2, 4}};
    auto pa = PatternArray::from_symbols(seq, GridSpec(2), 3);
    CHECK_EQ(pa.total(), 7u);
    CHECK_EQ(pa.count_of_address("214"), 1u);
    std::vector<Symbol> pat{4, 1, 2};
    CHECK_EQ(pa.count_of_pattern(pat), 1u);
    double s = 0; for (double v : pa.percentages()) s += v;
    CHECK_NEAR(s, 100.0, 1e-9);
    // coarsening an order-3 array equals counting order 2 directly, minus the first window's
    // oldest-dropped duplicate: compare on a long sequence instead (exact equality on interior windows)
    auto o2 = PatternArray::from_symbols(seq, GridSpec(2), 2).counts();
    auto c2 = pa.coarsen().counts();
    std::uint64_t diff = 0;
    for (std::size_t i = 0; i < o2.size(); ++i) diff += o2[i] > c2[i] ? o2[i] - c2[i] : c2[i] - o2[i];
    CHECK_EQ(diff, 1u); // only the very first pair has no order-3 window containing it as "newest two"
}

TEST_CASE("pattern array: uniform random data fills every grid evenly") {
    Rng rng(11);
    for (std::size_t k : {2, 3}) {
        GridSpec grid(k);
        auto seq = UniformSurrogate(grid.bins()).generate(200000, rng);
        auto pa = PatternArray::from_symbols(seq, grid, 2);
        double expect = 100.0 / static_cast<double>(pa.cells());
        double worst = 0;
        for (double v : pa.percentages()) worst = std::max(worst, std::fabs(v - expect) / expect);
        CHECK(worst < 0.15);
    }
}

TEST_CASE("pattern array: a periodic sequence occupies only a few boxes") {
    Rng rng(0);
    auto seq = PeriodicSurrogate({1, 2, 3, 4}, 4).generate(20000, rng);
    auto pa = PatternArray::from_symbols(seq, GridSpec(2), 6);
    CHECK_EQ(pa.cells() - pa.empty_cells(), 4u);
}

TEST_CASE("report: expected counts and forbidden boxes") {
    SymbolSequence seq{4, {}};
    for (int i = 0; i < 1000; ++i) seq.symbols.push_back(i % 2 ? 1 : 2);  // only 1-2 alternation
    auto pa = PatternArray::from_symbols(seq, GridSpec(2), 2);
    PatternReport rep(pa, seq.frequencies());
    auto top = rep.most_frequent(2);
    CHECK_EQ(top.size(), 2u);
    CHECK(top[0].pattern == "12" || top[0].pattern == "21");
    auto forb = rep.forbidden(10.0);  // 11 and 22 expected ~250 times each, never seen
    CHECK_EQ(forb.size(), 2u);
    CHECK(forb[0].p_if_empty < 1e-10);
}

TEST_CASE("similarity: proximity index properties") {
    Rng rng(5);
    GridSpec grid(3);
    auto a = PatternArray::from_symbols(UniformSurrogate(9).generate(5000, rng), grid, 2);
    auto b = PatternArray::from_symbols(WeightedSurrogate({5, 1, 1, 1, 1, 1, 1, 1, 1}).generate(5000, rng), grid, 2);
    ProximityIndex pi;
    CHECK_NEAR(pi.compare(a, a), 0.0, 1e-12);
    CHECK_NEAR(pi.compare(a, b), pi.compare(b, a), 1e-9);
    CHECK(pi.compare(a, b) > 0 && pi.compare(a, b) <= 100);
    // PI = half the L1 distance
    auto pa = a.percentages(), pb = b.percentages();
    double l1 = 0; for (std::size_t i = 0; i < pa.size(); ++i) l1 += std::fabs(pa[i] - pb[i]);
    CHECK_NEAR(pi.compare(a, b), l1 / 2, 1e-9);
    // never decreases with order
    auto a3 = PatternArray::from_symbols(UniformSurrogate(9).generate(5000, rng), grid, 3);
    auto b3 = PatternArray::from_symbols(UniformSurrogate(9).generate(5000, rng), grid, 3);
    CHECK(pi.compare(a3, b3) >= pi.compare(a3.coarsen(), b3.coarsen()) - 1e-9);
    // disjoint supports -> 100
    PatternArray x(GridSpec(2), 1), y(GridSpec(2), 1);
    x.add(0, 10); y.add(3, 4);
    CHECK_NEAR(pi.compare(x, y), 100.0, 1e-9);
    CHECK_THROWS(pi.compare(a, a3));
}

TEST_CASE("similarity: matrix is symmetric with zero diagonal") {
    Rng rng(9);
    GridSpec g(2);
    std::vector<PatternArray> v;
    for (int i = 0; i < 3; ++i) v.push_back(PatternArray::from_symbols(UniformSurrogate(4).generate(1000, rng), g, 2));
    auto m = similarity_matrix(v, ProximityIndex());
    CHECK_NEAR(m[0][0], 0.0, 1e-12);
    CHECK_NEAR(m[0][2], m[2][0], 1e-12);
}
