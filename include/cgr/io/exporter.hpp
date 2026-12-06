#pragma once
// Exporters write a PatternArray to disk. Add new formats by deriving from Exporter.

#include "cgr/analysis/report.hpp"
#include "cgr/io/svg.hpp"
#include "cgr/surrogate/significance.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace cgr {

class Exporter {
public:
    virtual ~Exporter() = default;
    /// Writes to `stem` + extension(); returns the path written.
    virtual std::filesystem::path write(const PatternArray& array, const std::filesystem::path& stem) const = 0;
    [[nodiscard]] virtual std::string extension() const = 0;
    [[nodiscard]] virtual std::string name() const = 0;
};

/// One row per box: index, address, pattern, count, percent.
class CsvExporter final : public Exporter {
public:
    std::filesystem::path write(const PatternArray& array, const std::filesystem::path& stem) const override;
    [[nodiscard]] std::string extension() const override { return ".csv"; }
    [[nodiscard]] std::string name() const override { return "csv"; }
};

/// PC plot image: the square, one block per box (row 0 at the bottom, as in the papers).
/// Colour uses a log scale spanning 3 decades below the largest box, so rare and common
/// patterns are both visible while near-uniform data still looks uniform.
class BmpExporter final : public Exporter {
public:
    explicit BmpExporter(std::size_t target_size = 512) : target_(target_size) {}
    std::filesystem::path write(const PatternArray& array, const std::filesystem::path& stem) const override;
    [[nodiscard]] std::string extension() const override { return ".bmp"; }
    [[nodiscard]] std::string name() const override { return "bmp"; }

private:
    std::size_t target_;
};

/// Same picture as BmpExporter, as PNG (easier to put into Word / slides).
class PngExporter final : public Exporter {
public:
    explicit PngExporter(std::size_t target_size = 512) : target_(target_size) {}
    std::filesystem::path write(const PatternArray& array, const std::filesystem::path& stem) const override;
    [[nodiscard]] std::string extension() const override { return ".png"; }
    [[nodiscard]] std::string name() const override { return "png"; }

private:
    std::size_t target_;
};

/// Publication figure (SVG): colour bar, region grid and labels 1..k^2, title, optional axis names.
/// The title gets ", order M" (and the segment name, if not "all") from the file stem
/// "<segment>_order<M>"; the subtitle is filled in from the data.
class SvgExporter final : public Exporter {
public:
    explicit SvgExporter(PcPlotStyle style = {}) : style_(std::move(style)) {}
    std::filesystem::path write(const PatternArray& array, const std::filesystem::path& stem) const override;
    [[nodiscard]] std::string extension() const override { return ".svg"; }
    [[nodiscard]] std::string name() const override { return "svg"; }

private:
    PcPlotStyle style_;
};

// ---- other writers ----
void write_points_csv(const PointCloud& points, const std::filesystem::path& path);
/// Density image of chaos-game points on the square.
void write_points_bmp(const PointCloud& points, const std::filesystem::path& path, std::size_t size = 512);
/// Same picture as PNG.
void write_points_png(const PointCloud& points, const std::filesystem::path& path, std::size_t size = 512);
void write_report_csv(const std::vector<PatternStat>& stats, const std::filesystem::path& path);
void write_matrix_csv(const std::vector<std::vector<double>>& m, const std::vector<std::string>& labels,
                      const std::filesystem::path& path);
void write_significance_csv(const SurrogateTestResult& r, const AddressCodec& codec, const std::filesystem::path& path);

} // namespace cgr
