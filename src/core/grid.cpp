#include "cgr/core/grid.hpp"

#include <string>

namespace cgr {

GridSpec::GridSpec(std::size_t k) : k_(k), bins_(0) {
    if (k < 2) throw CgrError("GridSpec: k must be >= 2");
    bins_ = k * k;
}

void GridSpec::check_label(Symbol label) const {
    if (label < 1 || label > bins_)
        throw CgrError("GridSpec: label " + std::to_string(label) + " outside 1.." + std::to_string(bins_));
}

std::size_t GridSpec::axis_digit(Symbol label, std::size_t axis) const {
    check_label(label);
    if (axis >= d()) throw CgrError("GridSpec: axis out of range");
    std::size_t v = label - 1;
    for (std::size_t a = 0; a < axis; ++a) v /= k_;
    return v % k_;
}

std::vector<std::size_t> GridSpec::cell_of(Symbol label) const {
    check_label(label);
    std::vector<std::size_t> c(d());
    std::size_t v = label - 1;
    for (std::size_t a = 0; a < d(); ++a) {
        c[a] = v % k_;
        v /= k_;
    }
    return c;
}

Symbol GridSpec::label_of(std::span<const std::size_t> cell) const {
    if (cell.size() != d()) throw CgrError("GridSpec::label_of: wrong number of axes");
    std::size_t v = 0, mult = 1;
    for (std::size_t a = 0; a < d(); ++a) {
        if (cell[a] >= k_) throw CgrError("GridSpec::label_of: cell index out of range");
        v += cell[a] * mult;
        mult *= k_;
    }
    return static_cast<Symbol>(v + 1);
}

std::vector<double> GridSpec::anchor(Symbol label) const {
    auto c = cell_of(label);
    std::vector<double> p(d());
    for (std::size_t a = 0; a < d(); ++a) p[a] = static_cast<double>(c[a]) / static_cast<double>(k_ - 1);
    return p;
}

} // namespace cgr
