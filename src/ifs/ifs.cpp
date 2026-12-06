#include "cgr/ifs/ifs.hpp"

#include <cmath>
#include <format>
#include <numbers>

namespace cgr {

GridIFS::GridIFS(GridSpec grid) : grid_(grid) {
    const std::size_t d = grid_.d(), n = grid_.bins();
    offsets_.resize(n * d);
    for (std::size_t i = 0; i < n; ++i) {
        auto c = grid_.cell_of(static_cast<Symbol>(i + 1));
        for (std::size_t a = 0; a < d; ++a)
            offsets_[i * d + a] = static_cast<double>(c[a]) / static_cast<double>(grid_.k());
    }
}

void GridIFS::apply(std::size_t index, std::span<double> p) const {
    const std::size_t d = grid_.d();
    if (index >= grid_.bins()) throw CgrError("GridIFS::apply: map index out of range");
    if (p.size() != d) throw CgrError("GridIFS::apply: point has wrong dimension");
    const double inv_k = 1.0 / static_cast<double>(grid_.k());
    const double* off = offsets_.data() + index * d;
    for (std::size_t a = 0; a < d; ++a) p[a] = p[a] * inv_k + off[a];
}

std::string GridIFS::name() const {
    return std::format("grid(k={}, d={}, bins={})", grid_.k(), grid_.d(), grid_.bins());
}

AffineIFS::AffineIFS(std::size_t dimension, std::vector<AffineMap> maps, std::string name)
    : dim_(dimension), maps_(std::move(maps)), name_(std::move(name)), scratch_(dimension) {
    if (dim_ == 0 || maps_.empty()) throw CgrError("AffineIFS: need a dimension and at least one map");
    for (const auto& m : maps_)
        if (m.matrix.size() != dim_ * dim_ || m.offset.size() != dim_)
            throw CgrError("AffineIFS: map has wrong shape");
}

void AffineIFS::apply(std::size_t index, std::span<double> p) const {
    if (index >= maps_.size()) throw CgrError("AffineIFS::apply: map index out of range");
    if (p.size() != dim_) throw CgrError("AffineIFS::apply: point has wrong dimension");
    const auto& m = maps_[index];
    for (std::size_t r = 0; r < dim_; ++r) {
        double s = m.offset[r];
        for (std::size_t c = 0; c < dim_; ++c) s += m.matrix[r * dim_ + c] * p[c];
        scratch_[r] = s;
    }
    for (std::size_t r = 0; r < dim_; ++r) p[r] = scratch_[r];
}

AffineIFS AffineIFS::toward_points(const std::vector<std::vector<double>>& points, double ratio, std::string name) {
    // p' = p + ratio*(v - p) = (1-ratio) p + ratio v
    if (points.empty()) throw CgrError("toward_points: no points");
    const std::size_t d = points.front().size();
    std::vector<AffineMap> maps;
    for (const auto& v : points) {
        AffineMap m;
        m.matrix.assign(d * d, 0.0);
        for (std::size_t i = 0; i < d; ++i) m.matrix[i * d + i] = 1.0 - ratio;
        for (std::size_t i = 0; i < d; ++i) m.offset.push_back(ratio * v.at(i));
        maps.push_back(std::move(m));
    }
    return AffineIFS(d, std::move(maps), std::move(name));
}

AffineIFS AffineIFS::sierpinski_triangle() {
    return toward_points({{0.0, 0.0}, {1.0, 0.0}, {0.5, std::sqrt(3.0) / 2.0}}, 0.5, "sierpinski_triangle");
}

AffineIFS AffineIFS::regular_polygon(std::size_t corners, double ratio) {
    std::vector<std::vector<double>> pts;
    for (std::size_t i = 0; i < corners; ++i) {
        double ang = std::numbers::pi / 2.0 + 2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(corners);
        pts.push_back({0.5 + 0.5 * std::cos(ang), 0.5 + 0.5 * std::sin(ang)});
    }
    return toward_points(pts, ratio, std::format("polygon({}, r={})", corners, ratio));
}

AffineIFS AffineIFS::barnsley_fern() {
    // Classic coefficients, then rescaled into roughly the unit square.
    std::vector<AffineMap> raw = {
        {{0.0, 0.0, 0.0, 0.16}, {0.0, 0.0}},
        {{0.85, 0.04, -0.04, 0.85}, {0.0, 1.6}},
        {{0.2, -0.26, 0.23, 0.22}, {0.0, 1.6}},
        {{-0.15, 0.28, 0.26, 0.24}, {0.0, 0.44}},
    };
    // Conjugate by S(p) = (p - t) * s to fit x in [-2.2, 2.7], y in [0, 10] into [0,1]^2.
    const double sx = 1.0 / 4.9, sy = 1.0 / 10.0, tx = -2.2;
    for (auto& m : raw) {
        // A' = S A S^-1 ; b' = S(A t + b) - S t   (with t=(tx,0), S=diag(sx,sy))
        double a = m.matrix[0], b = m.matrix[1], c = m.matrix[2], d = m.matrix[3];
        AffineMap n;
        n.matrix = {a, b * sx / sy, c * sy / sx, d};
        double ax = a * tx + m.offset[0], ay = c * tx + m.offset[1];
        n.offset = {(ax - tx) * sx, ay * sy};
        m = n;
    }
    return AffineIFS(2, std::move(raw), "barnsley_fern");
}

} // namespace cgr
