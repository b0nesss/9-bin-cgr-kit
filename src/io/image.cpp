#include "cgr/io/image.hpp"
#include "cgr/core/types.hpp"

#include <algorithm>
#include <array>
#include <fstream>

namespace cgr {

Image::Image(std::size_t width, std::size_t height, Rgb fill) : w_(width), h_(height), px_(width * height, fill) {
    if (!width || !height) throw CgrError("Image: zero size");
}

void Image::set(std::size_t x, std::size_t y, Rgb c) {
    if (x < w_ && y < h_) px_[y * w_ + x] = c;
}

Rgb Image::get(std::size_t x, std::size_t y) const { return px_.at(y * w_ + x); }

void Image::fill_rect(std::size_t x0, std::size_t y0, std::size_t w, std::size_t h, Rgb c) {
    for (std::size_t y = y0; y < y0 + h; ++y)
        for (std::size_t x = x0; x < x0 + w; ++x) set(x, y, c);
}

void Image::write_bmp(const std::filesystem::path& path) const {
    const std::size_t row = (w_ * 3 + 3) & ~std::size_t(3);
    const std::uint32_t data_size = static_cast<std::uint32_t>(row * h_);
    const std::uint32_t file_size = 54 + data_size;
    std::array<std::uint8_t, 54> hdr{};
    auto put32 = [&](std::size_t off, std::uint32_t v) {
        for (int i = 0; i < 4; ++i) hdr[off + i] = static_cast<std::uint8_t>(v >> (8 * i));
    };
    hdr[0] = 'B'; hdr[1] = 'M';
    put32(2, file_size);
    put32(10, 54);
    put32(14, 40);
    put32(18, static_cast<std::uint32_t>(w_));
    put32(22, static_cast<std::uint32_t>(h_));   // positive height = bottom-up rows
    hdr[26] = 1; hdr[28] = 24;
    put32(34, data_size);
    put32(38, 2835); put32(42, 2835);
    std::ofstream out(path, std::ios::binary);
    if (!out) throw CgrError("Image: cannot write " + path.string());
    out.write(reinterpret_cast<const char*>(hdr.data()), hdr.size());
    std::vector<std::uint8_t> line(row, 0);
    for (std::size_t y = 0; y < h_; ++y) {
        for (std::size_t x = 0; x < w_; ++x) {
            const Rgb& c = px_[y * w_ + x];
            line[x * 3] = c.b; line[x * 3 + 1] = c.g; line[x * 3 + 2] = c.r;
        }
        out.write(reinterpret_cast<const char*>(line.data()), static_cast<std::streamsize>(row));
    }
}

Rgb heat_colour(double t) {
    struct Stop { double t; double r, g, b; };
    static const std::array<Stop, 6> stops{{
        {0.00, 255, 255, 255}, {0.15, 255, 236, 160}, {0.40, 252, 174, 60},
        {0.65, 227, 74, 51},   {0.85, 179, 0, 0},     {1.00, 80, 20, 10}}};
    t = std::clamp(t, 0.0, 1.0);
    for (std::size_t i = 1; i < stops.size(); ++i) {
        if (t <= stops[i].t) {
            const auto& a = stops[i - 1];
            const auto& b = stops[i];
            double u = (t - a.t) / (b.t - a.t);
            return {static_cast<std::uint8_t>(a.r + u * (b.r - a.r)),
                    static_cast<std::uint8_t>(a.g + u * (b.g - a.g)),
                    static_cast<std::uint8_t>(a.b + u * (b.b - a.b))};
        }
    }
    return {80, 20, 10};
}

} // namespace cgr
