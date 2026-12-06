// cgr_verify: an INDEPENDENT check of the cgrkit library.
//
// This program does not include or link any cgrkit code. It re-derives everything from the
// definitions in the papers and the nine-bin rules, using exact integer arithmetic:
//
//   1. CSF 2023 paper, Fig. 2: sequence 412113424 on the 4-bin square -> points 3..9 lie in
//      order-3 boxes 214, 121, 112, 311, 431, 243, 424.
//   2. Comput Geosci 2023 paper, Fig. 2a: sequence 132144231 -> points 2..9 lie in order-2 boxes
//      31, 23, 12, 41, 44, 24, 32, 13.
//   3. A finished cgr_run on a 9-bin grid: replay <results>/sequence.csv with
//      T_i(x,y) = (x/3, y/3) + (col_i/3, row_i/3), compare with points.csv, read the box of every
//      point geometrically, and compare the counts with reports/all_order<M>_patterns.csv.
//
// Why exact arithmetic: with doubles, a long run of one symbol (e.g. 3,3,3,...) makes x round to
// exactly 1.0, after which the next few points are read into the wrong box. A point's position
// is  x = sum_j col(s_{n-j+1}) / k^j  + (1/2) / k^n.  Symbols older than H steps move the point by
// less than k^-H and can never push it across a box edge of order M < H, so keeping the last H
// symbols and scaling by D = 2 k^H gives an exact integer coordinate.
//
// Usage:  cgr_verify [results_dir]        (default: results/nine_bin_depth_mag)

#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

using i64 = std::int64_t;
constexpr int H = 25;  // history length; 2 * 3^25 ~ 1.7e12 fits easily in 64 bits

i64 ipow(i64 b, int e) { i64 r = 1; while (e-- > 0) r *= b; return r; }

int col(int symbol, int k) { return (symbol - 1) % k; }
int row(int symbol, int k) { return (symbol - 1) / k; }

// Exact scaled coordinates (numerators over D = 2 k^H) of the point reached after symbols 0..n.
std::pair<i64, i64> exact_point(const std::vector<int>& seq, std::size_t n, int k) {
    const std::size_t m = std::min<std::size_t>(H, n + 1);
    i64 nx = ipow(k, H - static_cast<int>(m)), ny = nx;       // the start point 1/2, shrunk m times
    for (std::size_t j = 1; j <= m; ++j) {
        const int s = seq[n + 1 - j];
        const i64 w = 2 * ipow(k, H - static_cast<int>(j));
        nx += col(s, k) * w;
        ny += row(s, k) * w;
    }
    return {nx, ny};
}

// Box address of order M read from the geometry: coarsest level first.
std::string box_of(std::pair<i64, i64> p, int k, int order) {
    const i64 cell = 2 * ipow(k, H - order);                   // width of one order-M box, scaled
    const i64 ix = p.first / cell, iy = p.second / cell;
    std::string a;
    for (int j = order - 1; j >= 0; --j) {
        const i64 kj = ipow(k, j);
        a += std::to_string(1 + (ix / kj) % k + k * ((iy / kj) % k));
    }
    return a;
}

// Same thing done the naive way with doubles (only to report how often it goes wrong).
std::string box_of_double(double x, double y, int k, int order) {
    const i64 side = ipow(k, order);
    i64 ix = static_cast<i64>(x * static_cast<double>(side)), iy = static_cast<i64>(y * static_cast<double>(side));
    ix = std::min(ix, side - 1); iy = std::min(iy, side - 1);
    std::string a;
    for (int j = order - 1; j >= 0; --j) {
        const i64 kj = ipow(k, j);
        a += std::to_string(1 + (ix / kj) % k + k * ((iy / kj) % k));
    }
    return a;
}

bool all_ok = true;
void check(const std::string& name, bool ok, const std::string& detail = "") {
    std::cout << (ok ? "PASS " : "FAIL ") << name << (detail.empty() ? "" : "  " + detail) << '\n';
    all_ok = all_ok && ok;
}

std::vector<int> digits(const std::string& s) {
    std::vector<int> v;
    for (char c : s) v.push_back(c - '0');
    return v;
}

void paper_example(const std::string& name, const std::string& seq_text, int order,
                   const std::vector<std::string>& expected) {
    auto seq = digits(seq_text);
    std::vector<std::string> got;
    for (std::size_t n = order - 1; n < seq.size(); ++n) got.push_back(box_of(exact_point(seq, n, 2), 2, order));
    std::string shown;
    for (const auto& g : got) shown += g + " ";
    check(name, got == expected, shown);
}

std::vector<std::vector<std::string>> read_csv(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open " + path);
    std::vector<std::vector<std::string>> rows;
    std::string line;
    std::getline(in, line);  // header
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::vector<std::string> cells;
        std::stringstream ss(line);
        std::string c;
        while (std::getline(ss, c, ',')) cells.push_back(c);
        rows.push_back(cells);
    }
    return rows;
}

} // namespace

int main(int argc, char** argv) try {
    paper_example("CSF Fig.2 (4-bin, order 3)", "412113424", 3, {"214", "121", "112", "311", "431", "243", "424"});
    paper_example("CompGeo Fig.2a (4-bin, order 2)", "132144231", 2, {"31", "23", "12", "41", "44", "24", "32", "13"});

    const std::string res = argc > 1 ? argv[1] : "results/nine_bin_depth_mag";
    const int k = 3;
    std::vector<int> seq;
    for (const auto& r : read_csv(res + "/sequence.csv")) seq.push_back(std::stoi(r.at(1)));
    const auto tool_pts = read_csv(res + "/points.csv");

    // points: tool vs the nine-bin rules
    double maxdiff = 0;
    for (std::size_t n = 0; n < seq.size() && n < tool_pts.size(); ++n) {
        auto p = exact_point(seq, n, k);
        const double D = 2.0 * static_cast<double>(ipow(k, H));
        maxdiff = std::max({maxdiff, std::abs(static_cast<double>(p.first) / D - std::stod(tool_pts[n][0])),
                            std::abs(static_cast<double>(p.second) / D - std::stod(tool_pts[n][1]))});
    }
    check("nine-bin points follow T1..T9", seq.size() == tool_pts.size() && maxdiff < 1e-8,
          "n=" + std::to_string(seq.size()) + ", max diff=" + std::to_string(maxdiff));

    for (int order : {2, 3}) {
        std::map<std::string, long> mine, tool, windows;
        long float_wrong = 0;
        double fx = 0.5, fy = 0.5;  // the naive double-precision chaos game, for the NOTE only
        for (std::size_t n = 0; n < seq.size(); ++n) {
            fx = fx / k + col(seq[n], k) / static_cast<double>(k);
            fy = fy / k + row(seq[n], k) / static_cast<double>(k);
            if (n + 1 < static_cast<std::size_t>(order)) continue;
            const auto exact = box_of(exact_point(seq, n, k), k, order);
            ++mine[exact];
            if (box_of_double(fx, fy, k, order) != exact) ++float_wrong;
            std::string w;  // last `order` symbols, newest first = the box address read off the sequence
            for (int j = 0; j < order; ++j) w += std::to_string(seq[n - j]);
            ++windows[w];
        }
        for (const auto& r : read_csv(res + "/reports/all_order" + std::to_string(order) + "_patterns.csv"))
            if (long c = std::stol(r.at(2)); c > 0) tool[r.at(0)] = c;
        long total = 0;
        for (const auto& [a, c] : mine) total += c;
        check("order-" + std::to_string(order) + ": tool box counts == exact geometry", mine == tool,
              std::to_string(mine.size()) + " non-empty boxes, " + std::to_string(total) + " points");
        check("order-" + std::to_string(order) + ": box address == last symbols read backwards", mine == windows);
        std::cout << "NOTE order-" << order << ": " << float_wrong << " points would be put in the wrong box "
                  << "if boxes were read from double-precision points\n";
    }
    return all_ok ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << "error: " << e.what() << '\n';
    return 2;
}
