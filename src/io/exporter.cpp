#include "cgr/io/exporter.hpp"
#include "cgr/io/image.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>

namespace cgr {

namespace {
std::ofstream open_out(const std::filesystem::path& p) {
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
    std::ofstream out(p);
    if (!out) throw CgrError("cannot write " + p.string());
    return out;
}
std::filesystem::path with_ext(std::filesystem::path stem, const std::string& ext) {
    stem += ext;
    return stem;
}
// Log-scale colour over a FIXED dynamic range of 3 decades below the maximum, so that
// near-uniform data looks uniform and only real differences show up. 0 stays white.
double norm_log(double v, double vmax) {
    if (v <= 0 || vmax <= 0) return 0.0;
    const double decades = 3.0;
    double t = 1.0 + std::log10(v / vmax) / decades;   // vmax -> 1, vmax/1000 -> 0
    return 0.08 + 0.92 * std::clamp(t, 0.0, 1.0);
}
} // namespace

std::filesystem::path CsvExporter::write(const PatternArray& a, const std::filesystem::path& stem) const {
    auto path = with_ext(stem, extension());
    auto out = open_out(path);
    out << "index,address,pattern,count,percent\n";
    const auto& codec = a.codec();
    for (std::size_t i = 0; i < a.cells(); ++i) {
        auto addr = codec.address_of(i);
        std::vector<Symbol> pat(addr.rbegin(), addr.rend());
        out << i << ',' << codec.to_string(addr) << ',' << codec.to_string(pat) << ',' << a.count(i) << ','
            << std::format("{:.6f}", a.percent(i)) << '\n';
    }
    return path;
}

namespace {
Image pc_image(const PatternArray& a, std::size_t target) {
    const std::size_t side = a.codec().side();
    const std::size_t px = std::max<std::size_t>(1, target / side);
    Image img(side * px, side * px, Rgb{255, 255, 255});
    auto pct = a.percentages();
    double vmax = 0;
    for (double v : pct) vmax = std::max(vmax, v);
    for (std::size_t i = 0; i < a.cells(); ++i) {
        if (pct[i] <= 0) continue;   // empty boxes stay white
        auto ax = a.codec().axis_indices(i);
        img.fill_rect(ax[0] * px, ax[1] * px, px, px, heat_colour(norm_log(pct[i], vmax)));
    }
    return img;
}
Image points_image(const PointCloud& pts, std::size_t size) {
    if (pts.dim != 2) throw CgrError("points image: points must be 2D");
    if (!pts.size()) throw CgrError("points image: no points");
    // Raster resolution adapts to the number of points (about 2 points per occupied pixel on average
    // for uniform data), then each raster cell is drawn as a block in the final image.
    const auto res = std::clamp<std::size_t>(
        static_cast<std::size_t>(std::sqrt(static_cast<double>(pts.size()) / 2.0)), 64, size);
    std::vector<std::uint32_t> hist(res * res, 0);
    for (std::size_t i = 0; i < pts.size(); ++i) {
        auto p = pts.point(i);
        auto x = static_cast<std::size_t>(std::clamp(p[0], 0.0, 0.999999) * static_cast<double>(res));
        auto y = static_cast<std::size_t>(std::clamp(p[1], 0.0, 0.999999) * static_cast<double>(res));
        ++hist[y * res + x];
    }
    const std::uint32_t mx = *std::max_element(hist.begin(), hist.end());
    const std::size_t block = std::max<std::size_t>(1, size / res);
    Image img(res * block, res * block);
    for (std::size_t y = 0; y < res; ++y)
        for (std::size_t x = 0; x < res; ++x) {
            auto c = hist[y * res + x];
            if (!c) continue;
            double t = mx > 1 ? 0.3 + 0.7 * std::log(static_cast<double>(c)) / std::log(static_cast<double>(mx)) : 1.0;
            img.fill_rect(x * block, y * block, block, block, heat_colour(t));
        }
    return img;
}
void ensure_parent(const std::filesystem::path& p) {
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
}
} // namespace

std::filesystem::path BmpExporter::write(const PatternArray& a, const std::filesystem::path& stem) const {
    auto path = with_ext(stem, extension());
    ensure_parent(path);
    pc_image(a, target_).write_bmp(path);
    return path;
}

std::filesystem::path PngExporter::write(const PatternArray& a, const std::filesystem::path& stem) const {
    auto path = with_ext(stem, extension());
    ensure_parent(path);
    pc_image(a, target_).write_png(path);
    return path;
}

std::filesystem::path SvgExporter::write(const PatternArray& a, const std::filesystem::path& stem) const {
    PcPlotStyle st = style_;
    const std::string name = stem.filename().string();
    std::string segment;
    if (auto pos = name.rfind("_order"); pos != std::string::npos) segment = name.substr(0, pos);
    st.title = std::format("{}{}order {}", st.title.empty() ? "PC plot" : st.title, ", ", a.order());
    if (!segment.empty() && segment != "all") st.title += ", segment " + segment;
    if (st.subtitle.empty())
        st.subtitle = std::format("{} bins · {} patterns · {} boxes, {} empty", a.grid().bins(), group_digits(a.total()),
                                  group_digits(a.cells()), group_digits(a.empty_cells()));
    return write_pc_svg(a, stem, st);
}

void write_points_csv(const PointCloud& pts, const std::filesystem::path& path) {
    auto out = open_out(path);
    out << "x,y\n";
    for (std::size_t i = 0; i < pts.size(); ++i) {
        auto p = pts.point(i);
        for (std::size_t a = 0; a < pts.dim; ++a) out << (a ? "," : "") << std::format("{:.10g}", p[a]);
        out << '\n';
    }
}

void write_points_bmp(const PointCloud& pts, const std::filesystem::path& path, std::size_t size) {
    ensure_parent(path);
    points_image(pts, size).write_bmp(path);
}

void write_points_png(const PointCloud& pts, const std::filesystem::path& path, std::size_t size) {
    ensure_parent(path);
    points_image(pts, size).write_png(path);
}

void write_report_csv(const std::vector<PatternStat>& stats, const std::filesystem::path& path) {
    auto out = open_out(path);
    out << "address,pattern,count,percent,expected_percent,expected_count,observed_over_expected,p_if_empty\n";
    for (const auto& s : stats)
        out << s.address << ',' << s.pattern << ',' << s.count << ',' << std::format("{:.6f}", s.percent) << ','
            << std::format("{:.6f}", s.expected_percent) << ',' << std::format("{:.4f}", s.expected_count) << ','
            << std::format("{:.4f}", s.ratio) << ',' << std::format("{:.6g}", s.p_if_empty) << '\n';
}

void write_matrix_csv(const std::vector<std::vector<double>>& m, const std::vector<std::string>& labels,
                      const std::filesystem::path& path) {
    auto out = open_out(path);
    out << "segment";
    for (const auto& l : labels) out << ',' << l;
    out << '\n';
    for (std::size_t i = 0; i < m.size(); ++i) {
        out << (i < labels.size() ? labels[i] : std::to_string(i));
        for (double v : m[i]) out << ',' << std::format("{:.4f}", v);
        out << '\n';
    }
}

void write_significance_csv(const SurrogateTestResult& r, const AddressCodec& codec, const std::filesystem::path& path) {
    auto out = open_out(path);
    out << "address,pattern,observed,surrogate_mean,surrogate_sd,z,p_high,p_low\n";
    for (const auto& b : r.boxes) {
        auto addr = codec.address_of(b.index);
        std::vector<Symbol> pat(addr.rbegin(), addr.rend());
        out << codec.to_string(addr) << ',' << codec.to_string(pat) << ',' << b.observed << ','
            << std::format("{:.4f},{:.4f},{:.4f},{:.6g},{:.6g}", b.surrogate_mean, b.surrogate_sd, b.z, b.p_high, b.p_low)
            << '\n';
    }
}

} // namespace cgr
