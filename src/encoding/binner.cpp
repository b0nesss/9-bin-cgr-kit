#include "cgr/encoding/binner.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace cgr {

// ---------------- EqualWidthBinner ----------------
EqualWidthBinner::EqualWidthBinner(std::size_t levels) : levels_(levels) {
    if (levels < 1) throw CgrError("EqualWidthBinner: levels must be >= 1");
}

EqualWidthBinner::EqualWidthBinner(std::size_t levels, double min, double max)
    : levels_(levels), min_(min), max_(max), fixed_(true), fitted_(true) {
    if (levels < 1) throw CgrError("EqualWidthBinner: levels must be >= 1");
    if (!(max > min)) throw CgrError("EqualWidthBinner: max must be > min");
}

void EqualWidthBinner::fit(std::span<const double> values) {
    if (fixed_) return;
    if (values.empty()) throw CgrError("EqualWidthBinner::fit: no values");
    auto [lo, hi] = std::minmax_element(values.begin(), values.end());
    min_ = *lo;
    max_ = *hi;
    if (max_ == min_) max_ = min_ + 1.0; // all values equal: everything goes to level 0
    fitted_ = true;
}

std::size_t EqualWidthBinner::assign(double value) const {
    if (!fitted_) throw CgrError("EqualWidthBinner: call fit() first or give a fixed range");
    double t = (value - min_) / (max_ - min_);
    auto idx = static_cast<long long>(std::floor(t * static_cast<double>(levels_)));
    idx = std::clamp<long long>(idx, 0, static_cast<long long>(levels_) - 1);
    return static_cast<std::size_t>(idx);
}

std::string EqualWidthBinner::name() const {
    return std::format("equal_width({}, [{}, {}])", levels_, min_, max_);
}

std::vector<double> EqualWidthBinner::edges() const {
    std::vector<double> e;
    for (std::size_t i = 1; i < levels_; ++i)
        e.push_back(min_ + (max_ - min_) * static_cast<double>(i) / static_cast<double>(levels_));
    return e;
}

// ---------------- QuantileBinner ----------------
QuantileBinner::QuantileBinner(std::size_t levels) : levels_(levels) {
    if (levels < 1) throw CgrError("QuantileBinner: levels must be >= 1");
}

void QuantileBinner::fit(std::span<const double> values) {
    if (values.empty()) throw CgrError("QuantileBinner::fit: no values");
    std::vector<double> v(values.begin(), values.end());
    std::sort(v.begin(), v.end());
    edges_.clear();
    for (std::size_t i = 1; i < levels_; ++i) {
        // value below which a fraction i/levels of the data lies (linear interpolation)
        double pos = static_cast<double>(i) / static_cast<double>(levels_) * static_cast<double>(v.size() - 1);
        auto lo = static_cast<std::size_t>(std::floor(pos));
        auto hi = std::min(lo + 1, v.size() - 1);
        double frac = pos - static_cast<double>(lo);
        edges_.push_back(v[lo] + frac * (v[hi] - v[lo]));
    }
    fitted_ = true;
}

std::size_t QuantileBinner::assign(double value) const {
    if (!fitted_) throw CgrError("QuantileBinner: call fit() first");
    return static_cast<std::size_t>(std::lower_bound(edges_.begin(), edges_.end(), value) - edges_.begin());
}

std::string QuantileBinner::name() const { return std::format("quantile({})", levels_); }

// ---------------- ThresholdBinner ----------------
ThresholdBinner::ThresholdBinner(std::vector<double> edges) : edges_(std::move(edges)) {
    if (!std::is_sorted(edges_.begin(), edges_.end()) ||
        std::adjacent_find(edges_.begin(), edges_.end()) != edges_.end())
        throw CgrError("ThresholdBinner: edges must be strictly increasing");
}

std::size_t ThresholdBinner::assign(double value) const {
    return static_cast<std::size_t>(std::lower_bound(edges_.begin(), edges_.end(), value) - edges_.begin());
}

std::string ThresholdBinner::name() const {
    std::string s = "thresholds(";
    for (std::size_t i = 0; i < edges_.size(); ++i) s += (i ? ", " : "") + std::format("{}", edges_[i]);
    return s + ")";
}

} // namespace cgr
