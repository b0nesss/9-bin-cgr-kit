#pragma once
// Publication figures as SVG (vector: sharp at any size; Word, PowerPoint, browsers and LaTeX's
// `svg` package open them). Two kinds:
//
//   * PC plot: the k^M x k^M box grid in a single-hue colour scale (log), white = empty box,
//     region grid lines, region labels 1..k^2, colour bar, title/subtitle, optional axis names.
//     Hovering a box in a browser shows its address, pattern, count and percent.
//   * Line chart: a few series over a shared x axis (e.g. Proximity Index per segment, one line
//     per order), with legend, direct end labels and hover values.

#include "cgr/analysis/pattern_array.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace cgr {

struct PcPlotStyle {
    std::string title;                    ///< e.g. "PC plot, order 3"
    std::string subtitle;                 ///< e.g. "n = 19,654 patterns · 729 boxes · 12 empty"
    std::string x_label, y_label;         ///< what the columns / rows mean (optional)
    std::vector<std::string> x_levels;    ///< names of the k columns, left to right (optional)
    std::vector<std::string> y_levels;    ///< names of the k rows, bottom to top (optional)
    std::size_t size = 440;               ///< side of the square in px
};

/// Writes the PC plot of `array`; returns the path written (stem + ".svg").
std::filesystem::path write_pc_svg(const PatternArray& array, const std::filesystem::path& stem, const PcPlotStyle& style);

/// Enrichment plot: each box coloured by observed / expected (expected = independent symbols with the
/// observed frequencies), on a diverging scale: red = more often than expected, blue = less, grey = as
/// expected. log2 scale clamped at x1/4 .. x4. Boxes expected fewer than `min_expected` times are drawn
/// white (too little data to say). `ratio[i]` and `expected[i]` are per box index.
std::filesystem::path write_ratio_svg(const PatternArray& array, const std::vector<double>& ratio,
                                      const std::vector<double>& expected, const std::filesystem::path& stem,
                                      const PcPlotStyle& style, double min_expected = 5.0);

struct LineSeries {
    std::string name;
    std::vector<double> y;                ///< one value per x position (NaN = gap)
    bool dashed = false;                  ///< e.g. a theory curve or a noise floor
    int colour = -1;                      ///< colour slot (default: the series' position)
    bool legend = true;                   ///< false: no legend entry or end label (e.g. its theory twin)
    bool markers = true;
};

struct LineChart {
    std::string title, subtitle, x_label, y_label;
    std::vector<double> x;                ///< x positions (if empty: 0, 1, 2, ...)
    std::vector<std::string> x_ticks;     ///< labels at the x positions (optional; else numbers)
    bool log_x = false;
    std::optional<double> y_min, y_max;   ///< default: 0 .. nice max
    std::vector<LineSeries> series;       ///< at most 8; colours follow series order
    std::string note;                     ///< small print under the chart (source, caveats)
};

std::filesystem::path write_line_svg(const LineChart& chart, const std::filesystem::path& path);

/// Numbers with thousands separators, e.g. 19654 -> "19,654".
std::string group_digits(std::uint64_t v);

} // namespace cgr
