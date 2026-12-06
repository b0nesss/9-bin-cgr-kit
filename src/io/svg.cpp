#include "cgr/io/svg.hpp"
#include "cgr/io/image.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>
#include <limits>
#include <sstream>

namespace cgr {

namespace {

// ---- design tokens (light chart surface) ----
constexpr const char* kFont = "system-ui, -apple-system, 'Segoe UI', Helvetica, Arial, sans-serif";
constexpr const char* kInk = "#191919";        // primary text
constexpr const char* kInk2 = "#666666";       // secondary text: axis ticks, legend, subtitle
constexpr const char* kGrid = "#e7e7e7";       // hairline grid
constexpr const char* kAxis = "#c2c2c2";       // baseline / axis
// Categorical series colours, fixed order (validated order: adjacent pairs are colour-blind safe).
constexpr const char* kSeries[] = {"#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"};

std::string esc(const std::string& s) {
    std::string o;
    for (char c : s) {
        switch (c) {
            case '&': o += "&amp;"; break;
            case '<': o += "&lt;"; break;
            case '>': o += "&gt;"; break;
            case '"': o += "&quot;"; break;
            default: o += c;
        }
    }
    return o;
}

std::string num(double v) { return std::format("{:.2f}", v); }

// Same log mapping as the BMP exporter: 3 decades below the largest box.
double norm_log(double v, double vmax) {
    if (v <= 0 || vmax <= 0) return 0.0;
    double t = 1.0 + std::log10(v / vmax) / 3.0;
    return 0.08 + 0.92 * std::clamp(t, 0.0, 1.0);
}

std::string pct_text(double p) {
    if (p >= 10) return std::format("{:.0f}%", p);
    if (p >= 1) return std::format("{:.1f}%", p);
    if (p >= 0.1) return std::format("{:.2f}%", p);
    return std::format("{:.3f}%", p);
}

void open_svg(std::ostringstream& o, double w, double h, const std::string& title) {
    o << std::format(R"(<svg xmlns="http://www.w3.org/2000/svg" width="{0}" height="{1}" viewBox="0 0 {0} {1}" )"
                     R"(font-family="{2}" role="img" aria-label="{3}">)",
                     num(w), num(h), kFont, esc(title))
      << '\n';
    o << std::format(R"(<rect width="{}" height="{}" fill="#ffffff"/>)", num(w), num(h)) << '\n';
}

void text(std::ostringstream& o, double x, double y, const std::string& s, double size, const char* fill,
          const char* anchor = "start", const std::string& extra = "") {
    o << std::format(R"(<text x="{}" y="{}" font-size="{}" fill="{}" text-anchor="{}"{}>{}</text>)", num(x), num(y),
                     num(size), fill, anchor, extra.empty() ? "" : " " + extra, esc(s))
      << '\n';
}

void save(const std::ostringstream& o, const std::filesystem::path& path) {
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path());
    std::ofstream f(path);
    if (!f) throw CgrError("cannot write " + path.string());
    f << o.str() << "</svg>\n";
}

// "Nice" tick step for a range, ~5 ticks.
double nice_step(double range) {
    if (range <= 0) return 1;
    const double raw = range / 5.0, mag = std::pow(10.0, std::floor(std::log10(raw)));
    for (double m : {1.0, 2.0, 2.5, 5.0, 10.0})
        if (raw <= m * mag) return m * mag;
    return 10 * mag;
}

std::string tick_text(double v, double step) {
    if (std::fabs(v) >= 1000 && std::fabs(v - std::round(v)) < 1e-9) return group_digits(static_cast<std::uint64_t>(std::llround(std::fabs(v))));
    const int decimals = step >= 1 ? 0 : static_cast<int>(std::ceil(-std::log10(step) - 1e-9));
    return std::format("{:.{}f}", v, decimals);
}

// Grid lines, region labels 1..k^2 and axis names of a PC-style square plot.
void draw_frame(std::ostringstream& o, const PatternArray& a, const PcPlotStyle& st, double left, double top, double S) {
    const std::size_t k = a.grid().k(), order = a.order();
    // grid: level-2 boundaries (thin), level-1 region boundaries (stronger), frame
    auto lines = [&](std::size_t parts, const char* colour, double width) {
        for (std::size_t j = 1; j < parts; ++j) {
            const double p = S * static_cast<double>(j) / static_cast<double>(parts);
            o << std::format(R"(<line x1="{0}" y1="{1}" x2="{0}" y2="{2}" stroke="{3}" stroke-width="{4}"/>)", num(left + p),
                             num(top), num(top + S), colour, width)
              << '\n';
            o << std::format(R"(<line x1="{0}" y1="{1}" x2="{2}" y2="{1}" stroke="{3}" stroke-width="{4}"/>)", num(left),
                             num(top + p), num(left + S), colour, width)
              << '\n';
        }
    };
    if (order >= 3) lines(k * k, "#9c9c9c", 0.5);
    if (order >= 2) lines(k, "#474747", 1.25);
    o << std::format(R"(<rect x="{}" y="{}" width="{}" height="{}" fill="none" stroke="#474747" stroke-width="1"/>)", num(left),
                     num(top), num(S), num(S))
      << '\n';

    // region labels 1..k^2 (top-left corner of each first-level region), with a white halo
    for (std::size_t r = 0; r < k; ++r)
        for (std::size_t c = 0; c < k; ++c) {
            const double x = left + S * static_cast<double>(c) / static_cast<double>(k) + 5;
            const double y = top + S - S * static_cast<double>(r + 1) / static_cast<double>(k) + 15;
            text(o, x, y, std::to_string(1 + c + k * r), 12.5, kInk, "start",
                 R"(font-weight="600" stroke="#ffffff" stroke-width="3" paint-order="stroke")");
        }

    // axis level names and labels
    for (std::size_t c = 0; c < st.x_levels.size() && c < k; ++c)
        text(o, left + S * (static_cast<double>(c) + 0.5) / static_cast<double>(k), top + S + 18, st.x_levels[c], 12, kInk2, "middle");
    if (!st.x_label.empty()) text(o, left + S / 2, top + S + (st.x_levels.empty() ? 20 : 40), st.x_label, 13, kInk, "middle");
    for (std::size_t r = 0; r < st.y_levels.size() && r < k; ++r) {
        const double y = top + S - S * (static_cast<double>(r) + 0.5) / static_cast<double>(k);
        text(o, left - 10, y, st.y_levels[r], 12, kInk2, "middle", std::format(R"t(transform="rotate(-90 {} {})")t", num(left - 10), num(y)));
    }
    if (!st.y_label.empty()) {
        const double x = left - (st.y_levels.empty() ? 14 : 34), y = top + S / 2;
        text(o, x, y, st.y_label, 13, kInk, "middle", std::format(R"t(transform="rotate(-90 {} {})")t", num(x), num(y)));
    }

}

} // namespace

std::string group_digits(std::uint64_t v) {
    std::string s = std::to_string(v), o;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (i && (s.size() - i) % 3 == 0) o += ',';
        o += s[i];
    }
    return o;
}

// ------------------------------------------------------------------ PC plot
std::filesystem::path write_pc_svg(const PatternArray& a, const std::filesystem::path& stem, const PcPlotStyle& st) {
    const auto& codec = a.codec();
    const std::size_t side = codec.side();
    const double S = static_cast<double>(st.size);
    const bool has_y = !st.y_label.empty() || !st.y_levels.empty();
    const double left = has_y ? 74 : 34, top = st.subtitle.empty() ? 52 : 70, right = 128;
    const bool has_x = !st.x_label.empty() || !st.x_levels.empty();
    const double bottom = has_x ? 64 : 30;
    const double W = left + S + right, H = top + S + bottom;
    const double cell = S / static_cast<double>(side);

    std::ostringstream o;
    open_svg(o, W, H, st.title);
    text(o, left, 28, st.title, 16, kInk, "start", R"(font-weight="600")");
    if (!st.subtitle.empty()) text(o, left, 48, st.subtitle, 12.5, kInk2);

    const auto pct = a.percentages();
    const double vmax = *std::max_element(pct.begin(), pct.end());

    // boxes
    if (a.cells() <= 6561) {
        o << "<g shape-rendering=\"crispEdges\">\n";
        for (std::size_t i = 0; i < a.cells(); ++i) {
            if (pct[i] <= 0) continue;
            auto ax = codec.axis_indices(i);
            const double x = left + static_cast<double>(ax[0]) * cell;
            const double y = top + S - static_cast<double>(ax[1] + 1) * cell;
            auto addr = codec.address_of(i);
            std::vector<Symbol> pat(addr.rbegin(), addr.rend());
            std::string pat_txt;
            for (std::size_t j = 0; j < pat.size(); ++j) pat_txt += (j ? "→" : "") + std::to_string(pat[j]);
            o << std::format(R"(<rect x="{}" y="{}" width="{}" height="{}" fill="{}"><title>box {} · pattern {} · {} ({})</title></rect>)",
                             num(x), num(y), num(cell + 0.02), num(cell + 0.02), hex(heat_colour(norm_log(pct[i], vmax))),
                             codec.to_string(addr), pat_txt, group_digits(a.count(i)), pct_text(pct[i]))
              << '\n';
        }
        o << "</g>\n";
    } else {
        // Too many boxes for one element each: embed them as a pixel image (one pixel per box).
        Image img(side, side, Rgb{255, 255, 255});
        for (std::size_t i = 0; i < a.cells(); ++i) {
            if (pct[i] <= 0) continue;
            auto ax = codec.axis_indices(i);
            img.set(ax[0], ax[1], heat_colour(norm_log(pct[i], vmax)));
        }
        o << std::format(R"(<image x="{}" y="{}" width="{}" height="{}" preserveAspectRatio="none" )"
                         R"(style="image-rendering:pixelated;image-rendering:crisp-edges" href="data:image/png;base64,{}"/>)",
                         num(left), num(top), num(S), num(S), base64(img.png_bytes()))
          << '\n';
    }

    draw_frame(o, a, st, left, top, S);

    // colour bar (log scale, 3 decades) + empty swatch
    const double bx = left + S + 26, bw = 14, bh = S - 44;
    text(o, bx, top - 8, "% of patterns", 12, kInk2);
    const int steps = 96;
    for (int j = 0; j < steps; ++j) {
        const double t0 = static_cast<double>(j) / steps;
        o << std::format(R"(<rect x="{}" y="{}" width="{}" height="{}" fill="{}" shape-rendering="crispEdges"/>)", num(bx),
                         num(top + bh - (t0 + 1.0 / steps) * bh), num(bw), num(bh / steps + 0.3),
                         hex(heat_colour(0.08 + 0.92 * (t0 + 0.5 / steps))))
          << '\n';
    }
    for (int d = 0; d <= 3; ++d) {
        const double v = vmax / std::pow(10.0, d), y = top + bh * static_cast<double>(d) / 3.0;
        o << std::format(R"(<line x1="{}" y1="{}" x2="{}" y2="{}" stroke="{}" stroke-width="1"/>)", num(bx + bw), num(y),
                         num(bx + bw + 4), num(y), kInk2)
          << '\n';
        text(o, bx + bw + 7, y + 4, (d == 3 ? "≤ " : "") + pct_text(v), 11.5, kInk2);
    }
    const double ey = top + S - 14;
    o << std::format(R"(<rect x="{}" y="{}" width="{}" height="14" fill="#ffffff" stroke="#474747" stroke-width="1"/>)", num(bx),
                     num(ey), num(bw))
      << '\n';
    text(o, bx + bw + 7, ey + 11, "0 (empty)", 11.5, kInk2);

    auto path = stem;
    path += ".svg";
    save(o, path);
    return path;
}


// ------------------------------------------------------------- enrichment
namespace {
Rgb mix(std::uint32_t a, std::uint32_t b, double u) {
    auto ch = [&](int sh) {
        const double x = (a >> sh) & 0xff, y = (b >> sh) & 0xff;
        return static_cast<std::uint8_t>(std::lround(x + u * (y - x)));
    };
    return {ch(16), ch(8), ch(0)};
}
// t in [-1, 1]: -1 deep blue, 0 neutral grey, +1 deep red
Rgb diverging(double t) {
    t = std::clamp(t, -1.0, 1.0);
    const std::uint32_t mid = 0xefefef;
    if (t >= 0) return t < 0.5 ? mix(mid, 0xec4647, t / 0.5) : mix(0xec4647, 0x8f1d1e, (t - 0.5) / 0.5);
    t = -t;
    return t < 0.5 ? mix(mid, 0x257de0, t / 0.5) : mix(0x257de0, 0x0e3d7e, (t - 0.5) / 0.5);
}
std::string ratio_text(double r) {
    if (r <= 0) return "0";
    return r >= 1 ? std::format("×{:.2g}", r) : std::format("×1/{:.2g}", 1.0 / r);
}
} // namespace

std::filesystem::path write_ratio_svg(const PatternArray& a, const std::vector<double>& ratio, const std::vector<double>& expected,
                                      const std::filesystem::path& stem, const PcPlotStyle& st, double min_expected) {
    const auto& codec = a.codec();
    const std::size_t side = codec.side();
    const double S = static_cast<double>(st.size);
    const bool has_y = !st.y_label.empty() || !st.y_levels.empty();
    const bool has_x = !st.x_label.empty() || !st.x_levels.empty();
    const double left = has_y ? 74 : 34, top = st.subtitle.empty() ? 52 : 70, right = 150, bottom = has_x ? 64 : 30;
    const double W = left + S + right, H = top + S + bottom, cell = S / static_cast<double>(side);
    auto t_of = [](double r) { return r <= 0 ? -1.0 : std::log2(r) / 2.0; };   // x4 -> +1, x1/4 -> -1

    std::ostringstream o;
    open_svg(o, W, H, st.title);
    text(o, left, 28, st.title, 16, kInk, "start", R"(font-weight="600")");
    if (!st.subtitle.empty()) text(o, left, 48, st.subtitle, 12.5, kInk2);
    if (a.cells() <= 6561) {
        o << "<g shape-rendering=\"crispEdges\">\n";
        for (std::size_t i = 0; i < a.cells(); ++i) {
            if (expected[i] < min_expected) continue;
            auto ax = codec.axis_indices(i);
            auto addr = codec.address_of(i);
            std::vector<Symbol> pat(addr.rbegin(), addr.rend());
            std::string pat_txt;
            for (std::size_t j = 0; j < pat.size(); ++j) pat_txt += (j ? "→" : "") + std::to_string(pat[j]);
            o << std::format(R"(<rect x="{}" y="{}" width="{}" height="{}" fill="{}"><title>box {} · pattern {} · observed {} · expected {:.1f} · {}</title></rect>)",
                             num(left + static_cast<double>(ax[0]) * cell), num(top + S - static_cast<double>(ax[1] + 1) * cell),
                             num(cell + 0.02), num(cell + 0.02), hex(diverging(t_of(ratio[i]))), codec.to_string(addr), pat_txt,
                             group_digits(a.count(i)), expected[i], ratio_text(ratio[i]))
              << '\n';
        }
        o << "</g>\n";
    } else {
        Image img(side, side, Rgb{255, 255, 255});
        for (std::size_t i = 0; i < a.cells(); ++i) {
            if (expected[i] < min_expected) continue;
            auto ax = codec.axis_indices(i);
            img.set(ax[0], ax[1], diverging(t_of(ratio[i])));
        }
        o << std::format(R"(<image x="{}" y="{}" width="{}" height="{}" preserveAspectRatio="none" )"
                         R"(style="image-rendering:pixelated;image-rendering:crisp-edges" href="data:image/png;base64,{}"/>)",
                         num(left), num(top), num(S), num(S), base64(img.png_bytes()))
          << '\n';
    }
    draw_frame(o, a, st, left, top, S);

    // diverging colour bar: x1/4 (bottom) .. x4 (top)
    const double bx = left + S + 26, bw = 14, bh = S - 44;
    text(o, bx, top - 8, "obs / expected", 12, kInk2);
    const int steps = 96;
    for (int j = 0; j < steps; ++j) {
        const double t0 = static_cast<double>(j) / steps;
        o << std::format(R"(<rect x="{}" y="{}" width="{}" height="{}" fill="{}" shape-rendering="crispEdges"/>)", num(bx),
                         num(top + bh - (t0 + 1.0 / steps) * bh), num(bw), num(bh / steps + 0.3), hex(diverging(2 * (t0 + 0.5 / steps) - 1)))
          << '\n';
    }
    const std::pair<double, const char*> ticks[] = {{4, "≥ ×4"}, {2, "×2"}, {1, "×1 (as expected)"}, {0.5, "×1/2"}, {0.25, "≤ ×1/4"}};
    for (const auto& [r, lab] : ticks) {
        const double y = top + bh - (t_of(r) + 1) / 2 * bh;
        o << std::format(R"(<line x1="{}" y1="{}" x2="{}" y2="{}" stroke="{}" stroke-width="1"/>)", num(bx + bw), num(y), num(bx + bw + 4), num(y), kInk2) << '\n';
        text(o, bx + bw + 7, y + 4, lab, 11.5, kInk2);
    }
    const double ey = top + S - 14;
    o << std::format(R"(<rect x="{}" y="{}" width="{}" height="14" fill="#ffffff" stroke="#474747" stroke-width="1"/>)", num(bx), num(ey), num(bw)) << '\n';
    text(o, bx + bw + 7, ey + 11, std::format("expected < {:g}", min_expected), 11.5, kInk2);

    auto path = stem;
    path += ".svg";
    save(o, path);
    return path;
}

// --------------------------------------------------------------- line chart
std::filesystem::path write_line_svg(const LineChart& ch, const std::filesystem::path& path) {
    if (ch.series.empty()) throw CgrError("write_line_svg: no series");
    if (ch.series.size() > 8) throw CgrError("write_line_svg: at most 8 series (fold the rest or split the chart)");
    std::size_t n = 0;
    for (const auto& s : ch.series) n = std::max(n, s.y.size());
    std::vector<double> xs = ch.x;
    if (xs.empty()) for (std::size_t i = 0; i < n; ++i) xs.push_back(static_cast<double>(i));
    if (xs.size() < n) throw CgrError("write_line_svg: fewer x values than y values");
    auto X = [&](double v) { return ch.log_x ? std::log10(v) : v; };

    std::size_t in_legend = 0, longest = 0;
    for (const auto& s : ch.series) if (s.legend) { ++in_legend; longest = std::max(longest, s.name.size()); }
    const bool direct = in_legend <= 4;
    auto colour = [&](std::size_t s) { return kSeries[(ch.series[s].colour >= 0 ? static_cast<std::size_t>(ch.series[s].colour) : s) % 8]; };
    const double left = 68, right = direct ? 24 + 6.8 * static_cast<double>(longest) : 28;
    const double top = (ch.subtitle.empty() ? 52 : 70) + 26, bottom = ch.note.empty() ? 58 : 76;
    const double pw = 560, ph = 280, W = left + pw + right, H = top + ph + bottom;

    double lo = std::numeric_limits<double>::infinity(), hi = -lo;
    for (const auto& s : ch.series)
        for (double v : s.y) if (std::isfinite(v)) { lo = std::min(lo, v); hi = std::max(hi, v); }
    const double y0 = ch.y_min.value_or(std::min(0.0, lo));
    double y1 = ch.y_max.value_or(hi);
    const double step = nice_step(y1 - y0);
    if (!ch.y_max) y1 = y0 + std::ceil((hi - y0) / step - 1e-9) * step;
    if (y1 <= y0) y1 = y0 + step;
    double x0 = X(xs.front()), x1 = X(xs[n - 1]);
    for (std::size_t i = 0; i < n; ++i) { x0 = std::min(x0, X(xs[i])); x1 = std::max(x1, X(xs[i])); }
    const double pad = (x1 - x0) * 0.04 + (x1 == x0 ? 1 : 0);
    x0 -= pad; x1 += pad;
    auto px = [&](double v) { return left + (X(v) - x0) / (x1 - x0) * pw; };
    auto py = [&](double v) { return top + ph - (v - y0) / (y1 - y0) * ph; };

    std::ostringstream o;
    open_svg(o, W, H, ch.title);
    text(o, left, 28, ch.title, 16, kInk, "start", R"(font-weight="600")");
    if (!ch.subtitle.empty()) text(o, left, 48, ch.subtitle, 12.5, kInk2);

    // legend row
    double lx = left;
    const double ly = top - 22;
    for (std::size_t s = 0; s < ch.series.size(); ++s) {
        if (!ch.series[s].legend) continue;
        o << std::format(R"(<line x1="{}" y1="{}" x2="{}" y2="{}" stroke="{}" stroke-width="2.5"{}/>)", num(lx), num(ly - 4),
                         num(lx + 18), num(ly - 4), colour(s), ch.series[s].dashed ? R"( stroke-dasharray="5 3")" : "")
          << '\n';
        text(o, lx + 24, ly, ch.series[s].name, 12, kInk2);
        lx += 24 + 6.8 * static_cast<double>(ch.series[s].name.size()) + 22;
    }

    // grid + y ticks
    for (double v = y0; v <= y1 + step * 1e-6; v += step) {
        const double y = py(v);
        o << std::format(R"(<line x1="{}" y1="{}" x2="{}" y2="{}" stroke="{}" stroke-width="1"/>)", num(left), num(y),
                         num(left + pw), num(y), std::fabs(v - y0) < 1e-12 ? kAxis : kGrid)
          << '\n';
        text(o, left - 8, y + 4, tick_text(v, step), 11.5, kInk2, "end", R"(font-variant-numeric="tabular-nums")");
    }
    // x ticks
    const std::size_t every = std::max<std::size_t>(1, (n + 23) / 24);
    for (std::size_t i = 0; i < n; i += every) {
        const double x = px(xs[i]);
        o << std::format(R"(<line x1="{0}" y1="{1}" x2="{0}" y2="{2}" stroke="{3}" stroke-width="1"/>)", num(x), num(top + ph),
                         num(top + ph + 4), kAxis)
          << '\n';
        std::string lab = i < ch.x_ticks.size() ? ch.x_ticks[i]
                          : (std::fabs(xs[i] - std::round(xs[i])) < 1e-9 ? group_digits(static_cast<std::uint64_t>(std::llround(std::max(0.0, xs[i]))))
                                                                          : std::format("{:g}", xs[i]));
        text(o, x, top + ph + 18, lab, 11.5, kInk2, "middle");
    }
    if (!ch.x_label.empty()) text(o, left + pw / 2, top + ph + 40, ch.x_label, 13, kInk, "middle");
    if (!ch.y_label.empty()) {
        const double x = 18, y = top + ph / 2;
        text(o, x, y, ch.y_label, 13, kInk, "middle", std::format(R"t(transform="rotate(-90 {} {})")t", num(x), num(y)));
    }

    // series: lines (broken at NaN), then markers with a surface ring and hover values
    struct End { double y; std::string name; };
    std::vector<End> ends;
    for (std::size_t s = 0; s < ch.series.size(); ++s) {
        const auto& se = ch.series[s];
        std::string pts;
        auto flush = [&] {
            if (!pts.empty())
                o << std::format(R"(<polyline points="{}" fill="none" stroke="{}" stroke-width="2" stroke-linejoin="round"{}/>)", pts,
                                 colour(s), se.dashed ? R"( stroke-dasharray="6 4")" : "")
                  << '\n';
            pts.clear();
        };
        for (std::size_t i = 0; i < se.y.size(); ++i) {
            if (!std::isfinite(se.y[i])) { flush(); continue; }
            pts += std::format("{},{} ", num(px(xs[i])), num(py(se.y[i])));
        }
        flush();
        double last = std::numeric_limits<double>::quiet_NaN();
        for (std::size_t i = 0; i < se.y.size(); ++i) {
            if (!std::isfinite(se.y[i])) continue;
            last = se.y[i];
            if (!se.markers) continue;
            const std::string xl = i < ch.x_ticks.size() ? ch.x_ticks[i] : std::format("{:g}", xs[i]);
            o << std::format(R"(<circle cx="{}" cy="{}" r="4" fill="{}" stroke="#ffffff" stroke-width="2"><title>{} · {}: {:.3g}</title></circle>)",
                             num(px(xs[i])), num(py(se.y[i])), colour(s), esc(se.name), esc(xl), se.y[i])
              << '\n';
        }
        if (std::isfinite(last) && se.legend) ends.push_back({py(last), se.name});
    }
    if (direct) {   // end labels, pushed apart so they never overlap
        std::sort(ends.begin(), ends.end(), [](const End& a, const End& b) { return a.y < b.y; });
        for (std::size_t i = 1; i < ends.size(); ++i) ends[i].y = std::max(ends[i].y, ends[i - 1].y + 14);
        for (const auto& e : ends) text(o, left + pw + 10, e.y + 4, e.name, 12, kInk);
    }
    if (!ch.note.empty()) text(o, left, H - 14, ch.note, 11, kInk2);
    save(o, path);
    return path;
}

} // namespace cgr
