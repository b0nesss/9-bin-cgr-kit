#include "test_framework.hpp"
#include "cgr/cgr.hpp"

using namespace cgr;

TEST_CASE("grid: labels follow the papers' and the nine-bin convention") {
    GridSpec sq(2);
    CHECK_EQ(sq.bins(), 4u);
    CHECK((sq.cell_of(1) == std::vector<std::size_t>{0, 0}));
    CHECK((sq.cell_of(2) == std::vector<std::size_t>{1, 0}));
    CHECK((sq.cell_of(3) == std::vector<std::size_t>{0, 1}));
    CHECK((sq.cell_of(4) == std::vector<std::size_t>{1, 1}));

    GridSpec nine(3);
    CHECK_EQ(nine.bins(), 9u);
    CHECK((nine.cell_of(1) == std::vector<std::size_t>{0, 0}));
    CHECK((nine.cell_of(3) == std::vector<std::size_t>{2, 0}));
    CHECK((nine.cell_of(5) == std::vector<std::size_t>{1, 1}));
    CHECK((nine.cell_of(7) == std::vector<std::size_t>{0, 2}));
    CHECK((nine.cell_of(9) == std::vector<std::size_t>{2, 2}));

    std::vector<std::size_t> c{1, 2};
    CHECK_EQ(nine.label_of(c), 8u);
    CHECK_THROWS(GridSpec(1));
    CHECK_THROWS(sq.cell_of(5));
}

TEST_CASE("grid: anchors are c/(k-1) (corners for k=2, {0,1/2,1} grid for k=3)") {
    GridSpec nine(3);
    auto a5 = nine.anchor(5);
    CHECK_NEAR(a5[0], 0.5, 1e-12);
    CHECK_NEAR(a5[1], 0.5, 1e-12);
    auto a9 = nine.anchor(9);
    CHECK_NEAR(a9[0], 1.0, 1e-12);
}

TEST_CASE("ifs: GridIFS matches the nine-bin rules T(x,y) = (x/3,y/3) + offset") {
    GridIFS ifs(3);
    std::vector<double> p{0.3, 0.6};
    ifs.apply_symbol(8, p);   // T8 = (x/3, y/3) + (1/3, 2/3)
    CHECK_NEAR(p[0], 0.1 + 1.0 / 3, 1e-12);
    CHECK_NEAR(p[1], 0.2 + 2.0 / 3, 1e-12);
    std::vector<double> q{0.3, 0.6};
    ifs.apply_symbol(1, q);   // T1 = (x/3, y/3)
    CHECK_NEAR(q[0], 0.1, 1e-12);
    CHECK_NEAR(q[1], 0.2, 1e-12);
}

TEST_CASE("ifs: GridIFS(2) is 'move halfway to the corner'") {
    GridIFS ifs(2);
    std::vector<double> p{0.5, 0.5};
    ifs.apply_symbol(4, p);
    CHECK_NEAR(p[0], 0.75, 1e-12);
    ifs.apply_symbol(1, p);
    CHECK_NEAR(p[0], 0.375, 1e-12);
    ifs.apply_symbol(2, p);
    CHECK_NEAR(p[0], 0.6875, 1e-12);
    CHECK_NEAR(p[1], 0.1875, 1e-12);
}

TEST_CASE("engine: paper Fig. 2 sequence 412113424 visits the published boxes") {
    SymbolSequence seq{4, {4, 1, 2, 1, 1, 3, 4, 2, 4}};
    GridIFS ifs(2);
    auto pts = ChaosGame().play(ifs, seq);
    CHECK_EQ(pts.size(), 9u);
    AddressCodec codec(GridSpec(2), 3);
    const char* expected[] = {"214", "121", "112", "311", "431", "243", "424"};
    for (std::size_t i = 2; i < 9; ++i) CHECK_EQ(codec.address_string(codec.index_from_point(pts.point(i))), std::string(expected[i - 2]));
}

TEST_CASE("engine: nine-bin example 7 3 -> box 37") {
    SymbolSequence seq{9, {7, 3}};
    GridIFS ifs(3);
    auto pts = ChaosGame().play(ifs, seq);
    AddressCodec codec(GridSpec(3), 2);
    CHECK_EQ(codec.address_string(codec.index_from_point(pts.point(1))), std::string("37"));
    CHECK_NEAR(pts.point(1)[0], 0.5 / 9 + 2.0 / 3, 1e-12);
}

TEST_CASE("engine: random driver keeps points inside the unit square, any IFS works") {
    Rng rng(1);
    auto tri = AffineIFS::sierpinski_triangle();
    RandomDriver drv(tri.size(), 5000);
    auto pts = ChaosGame({.skip = 20}).run(tri, drv, rng);
    CHECK_EQ(pts.size(), 4980u);
    bool inside = true;
    for (double v : pts.coords) inside = inside && v >= -1e-12 && v <= 1.0 + 1e-12;
    CHECK(inside);
}

TEST_CASE("engine: sequence with symbols beyond the grid is rejected") {
    SymbolSequence seq{9, {9, 1}};
    GridIFS ifs(2);
    CHECK_THROWS(ChaosGame().play(ifs, seq));
}
