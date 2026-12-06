#pragma once
// Minimal dependency-free RGB image with BMP and PNG output (opens on Windows, macOS, Linux).

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace cgr {

struct Rgb { std::uint8_t r = 255, g = 255, b = 255; };

class Image {
public:
    Image(std::size_t width, std::size_t height, Rgb fill = {});
    [[nodiscard]] std::size_t width() const noexcept { return w_; }
    [[nodiscard]] std::size_t height() const noexcept { return h_; }
    /// (x, y) with y = 0 at the BOTTOM, so images match the mathematical orientation of the plots.
    void set(std::size_t x, std::size_t y, Rgb c);
    [[nodiscard]] Rgb get(std::size_t x, std::size_t y) const;
    void fill_rect(std::size_t x0, std::size_t y0, std::size_t w, std::size_t h, Rgb c);
    void write_bmp(const std::filesystem::path& path) const;
    /// PNG file (uncompressed deflate blocks: larger than a normal PNG, but needs no zlib).
    void write_png(const std::filesystem::path& path) const;
    /// The bytes of the PNG file, e.g. to embed in an SVG.
    [[nodiscard]] std::vector<std::uint8_t> png_bytes() const;

private:
    std::size_t w_, h_;
    std::vector<Rgb> px_;
};

/// Colour for a value in (0, 1] on a single-hue sequential scale: light blue (small) -> dark blue
/// (large). Callers keep 0 / "empty" as white so that "never happened" stays distinct from "rare".
Rgb heat_colour(double t);

/// The same scale as "#rrggbb" text (for SVG).
std::string hex(Rgb c);

/// Standard base64 (for embedding PNG bytes in SVG).
std::string base64(const std::vector<std::uint8_t>& bytes);

} // namespace cgr
