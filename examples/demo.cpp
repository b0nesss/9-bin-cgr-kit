// cgr_demo: walks through the key ideas with the toolkit and writes pictures to ./demo_output
//   1. the papers' 4-bin example (Fig. 2)
//   2. the nine-bin rules from the supervisor's slide
//   3. why only "tiling" IFSs are usable for data analysis (fractal pictures)
//   4. random vs structured data on the nine-bin grid

#include "cgr/cgr.hpp"

#include <filesystem>
#include <format>
#include <iostream>

using namespace cgr;

static void show_walk(const GridSpec& grid, const SymbolSequence& seq, std::size_t order) {
    GridIFS ifs(grid);
    auto pts = ChaosGame().play(ifs, seq);
    AddressCodec codec(grid, order);
    std::cout << std::format("  {:>4} {:>6} {:>28} {:>10}\n", "step", "symbol", "point", "box");
    for (std::size_t i = 0; i < pts.size(); ++i) {
        auto p = pts.point(i);
        std::string coords = "(";
        for (std::size_t a = 0; a < p.size(); ++a) coords += std::format("{}{:.5f}", a ? ", " : "", p[a]);
        coords += ")";
        std::string box = i + 1 >= order ? codec.address_string(codec.index_from_point(p)) : "-";
        std::cout << std::format("  {:>4} {:>6} {:>28} {:>10}\n", i + 1, seq.symbols[i], coords, box);
    }
}

static int run();

int main() {
    try {
        return run();
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 2;
    }
}

static int run() {
    const std::filesystem::path out = "demo_output";
    std::filesystem::create_directories(out);

    std::cout << "=== 1. Papers' 4-bin square (k=2): sequence 412113424, order-3 boxes ===\n";
    show_walk(GridSpec(2), SymbolSequence{4, {4, 1, 2, 1, 1, 3, 4, 2, 4}}, 3);
    std::cout << "  Paper Fig. 2 lists boxes 214, 121, 112, 311, 431, 243, 424 for points 3..9.\n\n";

    std::cout << "=== 2. Nine-bin rules (k=3) ===\n";
    GridSpec nine(3);
    for (Symbol s = 1; s <= 9; ++s) {
        auto c = nine.cell_of(s);
        std::cout << std::format("  T{}(x,y) = (x/3, y/3) + ({}/3, {}/3)\n", s, c[0], c[1]);
    }
    std::cout << "  Length-2 addresses (top row first), as on the slide:\n";
    AddressCodec c2(nine, 2);
    for (std::size_t row = c2.side(); row-- > 0;) {
        std::cout << "   ";
        for (std::size_t col = 0; col < c2.side(); ++col) std::cout << ' ' << c2.address_string(col + row * c2.side());
        std::cout << '\n';
    }
    show_walk(nine, SymbolSequence{9, {7, 3, 5, 9}}, 2);
    std::cout << '\n';

    std::cout << "=== 3. Fractal pictures with the random chaos game (written as BMP) ===\n";
    Rng rng(2024);
    auto draw = [&](const IteratedFunctionSystem& ifs, const std::string& file) {
        RandomDriver drv(ifs.size(), 200000);
        auto pts = ChaosGame({.skip = 50}).run(ifs, drv, rng);
        write_points_bmp(pts, out / file, 512);
        std::cout << "  " << ifs.name() << " -> " << (out / file).string() << '\n';
    };
    draw(AffineIFS::sierpinski_triangle(), "sierpinski_triangle.bmp");
    draw(AffineIFS::regular_polygon(5, 0.5), "pentagon_half.bmp");
    draw(AffineIFS::barnsley_fern(), "barnsley_fern.bmp");
    draw(GridIFS(2), "random_square_4bin.bmp");
    draw(GridIFS(3), "random_square_9bin.bmp");
    std::cout << "  The triangle and pentagon make patterns from pure randomness; the grid IFSs fill evenly,\n"
                 "  which is why only grid IFSs are used to analyse data.\n\n";

    std::cout << "=== 4. Random vs structured data on the nine-bin grid (order 3 PC plots) ===\n";
    auto random = UniformSurrogate(9).generate(50000, rng);
    // structured: a Markov chain that prefers to stay in the same bin or step to a neighbour
    SymbolSequence structured{9, {}};
    Symbol cur = 5;
    std::uniform_real_distribution<double> u(0, 1);
    for (int i = 0; i < 50000; ++i) {
        double r = u(rng);
        if (r < 0.5) { /* stay */ }
        else if (r < 0.8) cur = static_cast<Symbol>(1 + (cur % 9));
        else cur = static_cast<Symbol>(1 + std::uniform_int_distribution<int>(0, 8)(rng));
        structured.symbols.push_back(cur);
    }
    BmpExporter bmp;
    ProximityIndex pi;
    auto pa_r = PatternArray::from_symbols(random, nine, 3);
    auto pa_s = PatternArray::from_symbols(structured, nine, 3);
    bmp.write(pa_r, out / "pc_random_9bin_order3");
    bmp.write(pa_s, out / "pc_structured_9bin_order3");
    std::cout << std::format("  Proximity index random vs structured: {:.2f}\n", pi.compare(pa_r, pa_s));
    PatternReport rep(pa_s, structured.frequencies());
    std::cout << "  Most over-represented patterns in the structured data (oldest first):\n";
    for (const auto& s : rep.most_over_represented(5))
        std::cout << std::format("    {}  observed {:.3f}%  expected {:.3f}%  ratio {:.1f}\n", s.pattern, s.percent,
                                 s.expected_percent, s.ratio);
    std::cout << "\nPictures written to " << std::filesystem::absolute(out).string() << '\n';
    return 0;
}
