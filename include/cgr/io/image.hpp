#pragma once
// Minimal dependency-free RGB image with BMP output (opens on Windows, macOS, Linux).

#include <cstdint>
#include <filesystem>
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

private:
    std::size_t w_, h_;
    std::vector<Rgb> px_;
};

/// Colour for a value in [0, 1]: white (0) -> yellow -> orange -> red -> dark brown (1),
/// similar to the colour bars in the source papers.
Rgb heat_colour(double t);

} // namespace cgr
