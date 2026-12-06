// cgr_grid_compare: what does a finer grid (e.g. nine bins) show that a coarser one (e.g. four bins) hides?
//
// Input: two finished cgr_run results on the SAME records, where every coarse symbol is a merge of fine
// symbols (e.g. 9 bins = 3 depth x 3 magnitude classes, 4 bins = 2 x 2 obtained by merging classes), and
// both runs made a surrogate test of the same type and order.
//
// Each fine box (pattern) has a coarse "parent" box: map every symbol of its address. For every fine box
// that the surrogate test flags (preferred or avoided at p <= alpha), the parent is classified:
//   * also visible in the coarse grid  - parent flagged in the same direction
//   * hidden by merging                - parent not flagged (diluted or cancelled by its siblings)
//   * reversed by merging              - parent flagged in the opposite direction
// and, for fairness, coarse boxes that are flagged although none of their fine children is
// ("only visible coarse": pooling gives each coarse box more data and therefore more power).
//
// Usage (key=value arguments):
//   cgr_grid_compare fine=results/eq_9bin_depth_mag coarse=results/eq_4bin_depth_mag
//                    map=1:1,2:2,3:2,4:3,5:4,6:4,7:3,8:4,9:4  order=2  type=shuffle  alpha=0.01
//                    names="S/small,I/small,D/small,S/mid,I/mid,D/mid,S/large,I/large,D/large"
// Writes <fine>/grid_compare/<type>_order<M>.md and .csv

#include "cgr/io/svg.hpp"   // group_digits only

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct Box {
    std::string address, pattern;
    double observed = 0, mean = 0, sd = 0, z = 0, p_high = 1, p_low = 1;
};

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, sep)) out.push_back(item);
    return out;
}

std::map<std::string, Box> read_boxes(const std::filesystem::path& p) {
    std::ifstream in(p);
    if (!in) throw std::runtime_error("cannot open " + p.string() + " (did that run include this surrogate type and order?)");
    std::map<std::string, Box> boxes;
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        auto c = split(line, ',');
        if (c.size() < 8) continue;
        Box b{c[0], c[1], std::stod(c[2]), std::stod(c[3]), std::stod(c[4]), std::stod(c[5]), std::stod(c[6]), std::stod(c[7])};
        boxes[b.address] = b;
    }
    return boxes;
}

int direction(const Box& b, double alpha) { return b.p_high <= alpha ? +1 : b.p_low <= alpha ? -1 : 0; }

} // namespace

int main(int argc, char** argv) try {
    std::map<std::string, std::string> arg{{"order", "2"}, {"type", "shuffle"}, {"alpha", "0.01"}};
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto eq = a.find('=');
        if (eq == std::string::npos) throw std::runtime_error("arguments are key=value, got '" + a + "'");
        arg[a.substr(0, eq)] = a.substr(eq + 1);
    }
    for (const char* need : {"fine", "coarse", "map"})
        if (!arg.contains(need)) throw std::runtime_error(std::string("missing argument ") + need + "=...");
    const std::filesystem::path fine_dir = arg["fine"], coarse_dir = arg["coarse"];
    const std::string type = arg["type"];
    const int order = std::stoi(arg["order"]);
    const double alpha = std::stod(arg["alpha"]);

    std::map<char, char> to_coarse;   // fine symbol digit -> coarse symbol digit
    for (const auto& pair : split(arg["map"], ',')) {
        auto kv = split(pair, ':');
        if (kv.size() != 2 || kv[0].size() != 1 || kv[1].size() != 1) throw std::runtime_error("map entries look like 3:2");
        to_coarse[kv[0][0]] = kv[1][0];
    }
    std::vector<std::string> names;
    if (arg.contains("names")) names = split(arg["names"], ',');
    auto describe = [&](const std::string& pattern) {   // oldest first, e.g. "251" -> "I/small -> I/mid -> S/small"
        if (names.empty()) return pattern;
        std::string s;
        for (char c : pattern) {
            const auto i = static_cast<std::size_t>(c - '1');
            s += (s.empty() ? "" : " → ") + (i < names.size() ? names[i] : std::string(1, c));
        }
        return s;
    };

    const auto file = std::format("surrogate/{}_order{}.csv", type, order);
    auto fine = read_boxes(fine_dir / file);
    auto coarse = read_boxes(coarse_dir / file);
    auto parent_of = [&](const std::string& address) {
        std::string p;
        for (char c : address) {
            auto it = to_coarse.find(c);
            if (it == to_coarse.end()) throw std::runtime_error(std::string("symbol ") + c + " missing from map");
            p += it->second;
        }
        return p;
    };

    struct Row { Box f; Box c; int df, dc; std::string cls; };
    std::vector<Row> flagged;
    std::map<std::string, int> children_flagged;
    std::size_t also = 0, hidden = 0, reversed = 0;
    for (const auto& [addr, f] : fine) {
        const int df = direction(f, alpha);
        const auto pit = coarse.find(parent_of(addr));
        if (pit == coarse.end()) throw std::runtime_error("parent box " + parent_of(addr) + " not in the coarse run");
        if (df == 0) continue;
        ++children_flagged[pit->first];
        const int dc = direction(pit->second, alpha);
        std::string cls = dc == df ? "also visible in coarse grid" : dc == 0 ? "hidden by merging" : "reversed by merging";
        (dc == df ? also : dc == 0 ? hidden : reversed)++;
        flagged.push_back({f, pit->second, df, dc, cls});
    }
    std::size_t coarse_flagged = 0, coarse_only = 0;
    for (const auto& [addr, c] : coarse) {
        if (direction(c, alpha) == 0) continue;
        ++coarse_flagged;
        if (!children_flagged.contains(addr)) ++coarse_only;
    }

    const auto out_dir = fine_dir / "grid_compare";
    std::filesystem::create_directories(out_dir);
    {
        std::ofstream csv(out_dir / std::format("{}_order{}.csv", type, order));
        csv << "fine_address,fine_pattern,description,direction,observed,surrogate_mean,obs_over_mean,z,p,"
               "coarse_address,coarse_observed,coarse_surrogate_mean,coarse_obs_over_mean,coarse_z,coarse_p,class\n";
        for (const auto& r : flagged)
            csv << std::format("{},{},\"{}\",{},{:.0f},{:.2f},{:.3f},{:.2f},{:.4g},{},{:.0f},{:.2f},{:.3f},{:.2f},{:.4g},{}\n",
                               r.f.address, r.f.pattern, describe(r.f.pattern), r.df > 0 ? "preferred" : "avoided", r.f.observed,
                               r.f.mean, r.f.mean > 0 ? r.f.observed / r.f.mean : 0.0, r.f.z, r.df > 0 ? r.f.p_high : r.f.p_low,
                               r.c.address, r.c.observed, r.c.mean, r.c.mean > 0 ? r.c.observed / r.c.mean : 0.0, r.c.z,
                               std::min(r.c.p_high, r.c.p_low), r.cls);
    }

    std::ostringstream md;
    md << std::format("# Fine vs coarse grid: {} test, order {}\n\n", type, order);
    md << std::format("* fine run: `{}` ({} boxes)\n* coarse run: `{}` ({} boxes)\n* symbol map (fine:coarse): `{}`\n"
                      "* a box is flagged if p <= {} in the {} surrogate test (preferred = occurs more often than in the "
                      "surrogates, avoided = less often)\n\n",
                      fine_dir.string(), fine.size(), coarse_dir.string(), coarse.size(), arg["map"], alpha, type);
    md << "| | count |\n|---|---|\n";
    md << std::format("| fine boxes flagged | {} (about {:.1f} expected by chance alone) |\n", flagged.size(),
                      2 * alpha * static_cast<double>(fine.size()));
    md << std::format("| ... also visible in the coarse grid (parent flagged, same direction) | {} |\n", also);
    md << std::format("| ... **hidden by merging** (parent not flagged) | **{}** |\n", hidden);
    md << std::format("| ... **reversed by merging** (parent flagged the other way) | **{}** |\n", reversed);
    md << std::format("| coarse boxes flagged | {} (about {:.1f} expected by chance alone) |\n", coarse_flagged,
                      2 * alpha * static_cast<double>(coarse.size()));
    md << std::format("| ... with no flagged fine child (pooling adds power) | {} |\n\n", coarse_only);

    auto table = [&](const std::string& title, const std::string& cls, std::size_t n) {
        std::vector<Row> v;
        for (const auto& r : flagged) if (r.cls == cls) v.push_back(r);
        if (v.empty()) return;
        std::sort(v.begin(), v.end(), [](const Row& a, const Row& b) { return std::fabs(a.f.z) > std::fabs(b.f.z); });
        md << "## " << title << "\n\n";
        md << "Sorted by strength (|z|). Pattern = events in time order. obs/exp = observed count / mean count in the surrogates.\n\n";
        md << "| pattern | events in order | fine: observed | fine: obs/exp | fine: z | coarse parent | coarse: obs/exp | coarse: z |\n";
        md << "|---|---|---|---|---|---|---|---|\n";
        for (std::size_t i = 0; i < v.size() && i < n; ++i) {
            const auto& r = v[i];
            md << std::format("| {} | {} | {:.0f} | {:.2f} | {:+.1f} | {} | {:.2f} | {:+.1f} |\n", r.f.pattern, describe(r.f.pattern),
                              r.f.observed, r.f.mean > 0 ? r.f.observed / r.f.mean : 0.0, r.f.z, std::string(r.c.pattern),
                              r.c.mean > 0 ? r.c.observed / r.c.mean : 0.0, r.c.z);
        }
        md << '\n';
    };
    table("Patterns hidden by merging", "hidden by merging", 15);
    table("Patterns reversed by merging", "reversed by merging", 15);
    table("Patterns visible in both grids", "also visible in coarse grid", 10);
    md << "All flagged fine boxes: `" << std::format("{}_order{}.csv", type, order) << "` in this folder.\n";

    const auto md_path = out_dir / std::format("{}_order{}.md", type, order);
    std::ofstream(md_path) << md.str();
    std::cout << md.str() << "\nwritten: " << md_path.string() << '\n';
    return 0;
} catch (const std::exception& e) {
    std::cerr << "error: " << e.what() << '\n';
    return 1;
}
