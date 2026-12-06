// custom_components: how a later application plugs its own pieces into the toolkit.
//
//  * LogBinner        - a new Binner (polymorphism: derive and override)
//  * zone encoder     - a FunctionEncoder deciding the zone from latitude/longitude
//  * registration     - make the new binner available to config files by name
//
// Usage: custom_components <catalogue.csv>   (e.g. the output of make_synthetic_quakes)

#include "cgr/cgr.hpp"

#include <cmath>
#include <format>
#include <iostream>

using namespace cgr;

// A binner on a log scale: useful for quantities spanning orders of magnitude (depth 1..700 km,
// trading volume, river flow...). Only the virtual functions of Binner need to be written.
class LogBinner final : public Binner {
public:
    LogBinner(std::size_t levels, double lo, double hi) : inner_(levels, std::log10(lo), std::log10(hi)) {}
    [[nodiscard]] std::size_t levels() const override { return inner_.levels(); }
    [[nodiscard]] std::size_t assign(double v) const override { return inner_.assign(std::log10(std::max(v, 1e-12))); }
    [[nodiscard]] std::string name() const override { return std::format("log({})", inner_.levels()); }
    [[nodiscard]] std::vector<double> edges() const override {
        auto e = inner_.edges();
        for (auto& x : e) x = std::pow(10.0, x);
        return e;
    }
    [[nodiscard]] std::unique_ptr<Binner> clone() const override { return std::make_unique<LogBinner>(*this); }

private:
    EqualWidthBinner inner_;
};

static int run(int argc, char** argv);

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 2;
    }
}

static int run(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: custom_components <catalogue.csv>\n";
        return 1;
    }
    // 1) Register the new binner so config files can say  binner = log
    Registry::instance().binners.add("log", [](const ConfigSection& s) -> std::unique_ptr<Binner> {
        return std::make_unique<LogBinner>(s.get_size("levels"), s.get_double("min", 1.0), s.get_double("max", 700.0));
    });

    // 2) Load data and build a 9-bin encoding: x-axis = zone group by longitude (3 levels),
    //    y-axis = depth on a log scale (3 levels).
    Dataset data = CsvSource(argv[1]).load();
    FunctionEncoder lon_band(3, [](const Record& r) {
        double lon = r.number("longitude");
        return lon < 72.0 ? Symbol{1} : lon < 89.0 ? Symbol{2} : Symbol{3};
    }, "longitude band");
    LogBinner depth_bins(3, 1.0, 700.0);

    GridSpec grid(3);
    SymbolSequence seq{grid.bins(), {}};
    for (const auto& r : data.records) {
        std::size_t x = lon_band.encode(r) - 1;
        std::size_t y = depth_bins.assign(r.number("depth"));
        std::vector<std::size_t> cell{x, y};
        seq.symbols.push_back(grid.label_of(cell));
    }

    // 3) Analyse with the standard components.
    auto pa = PatternArray::from_symbols(seq, grid, 2);
    PatternReport rep(pa, seq.frequencies());
    std::cout << std::format("{} events, grid k=3 d=2, order 2\n", seq.size());
    std::cout << "Most over-represented 2-event patterns (oldest first):\n";
    for (const auto& s : rep.most_over_represented(5))
        std::cout << std::format("  {}  {:.2f}% (expected {:.2f}%)\n", s.pattern, s.percent, s.expected_percent);
    BmpExporter().write(pa, "custom_lonband_logdepth_order2");
    std::cout << "Wrote custom_lonband_logdepth_order2.bmp\n";

    // 4) The registered binner is now usable from configuration, exactly like the built-ins:
    auto cfg = Config::parse("[attribute.depth]\ntype = numeric\nbinner = log\nlevels = 3\n");
    auto attr = Registry::instance().attributes.create("numeric", cfg.section("attribute.depth"));
    std::cout << "Config-created attribute: " << attr->describe() << '\n';
    return 0;
}
