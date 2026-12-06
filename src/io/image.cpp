#include "cgr/io/image.hpp"
#include "cgr/core/types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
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
    // Sequential blue ramp, steps 100..700 (light -> dark).
    static const std::array<std::uint32_t, 13> ramp{0xcce3fd, 0xb6d5f8, 0x9dc8f7, 0x84b9f3, 0x6aabf1, 0x519ced, 0x338ced,
                                                    0x257de0, 0x2370cd, 0x1b64be, 0x1757ac, 0x0f4a96, 0x0e3d7e};
    t = std::clamp(t, 0.0, 1.0) * static_cast<double>(ramp.size() - 1);
    const auto i = std::min<std::size_t>(static_cast<std::size_t>(t), ramp.size() - 2);
    const double u = t - static_cast<double>(i);
    auto ch = [&](int shift) {
        const double a = (ramp[i] >> shift) & 0xff, b = (ramp[i + 1] >> shift) & 0xff;
        return static_cast<std::uint8_t>(std::lround(a + u * (b - a)));
    };
    return {ch(16), ch(8), ch(0)};
}

std::string hex(Rgb c) {
    static const char* d = "0123456789abcdef";
    std::string s = "#";
    for (std::uint8_t v : {c.r, c.g, c.b}) { s += d[v >> 4]; s += d[v & 15]; }
    return s;
}

std::string base64(const std::vector<std::uint8_t>& in) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((in.size() + 2) / 3 * 4);
    for (std::size_t i = 0; i < in.size(); i += 3) {
        std::uint32_t v = static_cast<std::uint32_t>(in[i]) << 16;
        if (i + 1 < in.size()) v |= static_cast<std::uint32_t>(in[i + 1]) << 8;
        if (i + 2 < in.size()) v |= in[i + 2];
        out += t[(v >> 18) & 63];
        out += t[(v >> 12) & 63];
        out += i + 1 < in.size() ? t[(v >> 6) & 63] : '=';
        out += i + 2 < in.size() ? t[v & 63] : '=';
    }
    return out;
}

namespace {
std::uint32_t crc32(const std::uint8_t* p, std::size_t n, std::uint32_t crc = 0) {
    static const auto table = [] {
        std::array<std::uint32_t, 256> tb{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            tb[i] = c;
        }
        return tb;
    }();
    crc = ~crc;
    for (std::size_t i = 0; i < n; ++i) crc = table[(crc ^ p[i]) & 0xff] ^ (crc >> 8);
    return ~crc;
}
void put_be32(std::vector<std::uint8_t>& v, std::uint32_t x) {
    for (int s = 24; s >= 0; s -= 8) v.push_back(static_cast<std::uint8_t>(x >> s));
}
void chunk(std::vector<std::uint8_t>& out, const char* type, const std::vector<std::uint8_t>& data) {
    put_be32(out, static_cast<std::uint32_t>(data.size()));
    std::vector<std::uint8_t> body(type, type + 4);
    body.insert(body.end(), data.begin(), data.end());
    out.insert(out.end(), body.begin(), body.end());
    put_be32(out, crc32(body.data(), body.size()));
}
} // namespace

std::vector<std::uint8_t> Image::png_bytes() const {
    // Raw scanlines, top row first (our y = 0 is the bottom), each with filter byte 0.
    std::vector<std::uint8_t> raw;
    raw.reserve(h_ * (w_ * 3 + 1));
    for (std::size_t r = 0; r < h_; ++r) {
        raw.push_back(0);
        for (std::size_t x = 0; x < w_; ++x) {
            const Rgb& c = px_[(h_ - 1 - r) * w_ + x];
            raw.push_back(c.r); raw.push_back(c.g); raw.push_back(c.b);
        }
    }
    // zlib stream made of "stored" deflate blocks (no compression) + Adler-32.
    std::vector<std::uint8_t> z{0x78, 0x01};
    for (std::size_t pos = 0; pos < raw.size() || pos == 0;) {
        const std::size_t len = std::min<std::size_t>(65535, raw.size() - pos);
        const bool last = pos + len >= raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back(static_cast<std::uint8_t>(len & 0xff)); z.push_back(static_cast<std::uint8_t>(len >> 8));
        z.push_back(static_cast<std::uint8_t>(~len & 0xff)); z.push_back(static_cast<std::uint8_t>((~len >> 8) & 0xff));
        z.insert(z.end(), raw.begin() + static_cast<std::ptrdiff_t>(pos), raw.begin() + static_cast<std::ptrdiff_t>(pos + len));
        pos += len;
        if (last) break;
    }
    std::uint32_t a = 1, b = 0;
    for (std::uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    put_be32(z, (b << 16) | a);

    std::vector<std::uint8_t> out{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    std::vector<std::uint8_t> ihdr;
    put_be32(ihdr, static_cast<std::uint32_t>(w_));
    put_be32(ihdr, static_cast<std::uint32_t>(h_));
    ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});   // 8-bit, truecolour RGB, deflate, no filter, no interlace
    chunk(out, "IHDR", ihdr);
    chunk(out, "IDAT", z);
    chunk(out, "IEND", {});
    return out;
}

void Image::write_png(const std::filesystem::path& path) const {
    auto bytes = png_bytes();
    std::ofstream out(path, std::ios::binary);
    if (!out) throw CgrError("Image: cannot write " + path.string());
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

} // namespace cgr
