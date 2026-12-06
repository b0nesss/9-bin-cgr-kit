#include "cgr/analysis/pattern_array.hpp"

#include <algorithm>

namespace cgr {

PatternArray::PatternArray(GridSpec grid, std::size_t order) : codec_(grid, order), counts_(codec_.cells(), 0) {}

PatternArray PatternArray::from_symbols(const SymbolSequence& seq, GridSpec grid, std::size_t order) {
    seq.validate();
    if (seq.alphabet > grid.bins())
        throw CgrError("PatternArray: sequence alphabet (" + std::to_string(seq.alphabet) +
                       ") exceeds grid bins (" + std::to_string(grid.bins()) + ")");
    PatternArray pa(grid, order);
    const auto& s = seq.symbols;
    if (s.size() < order) return pa;
    // Rolling update per axis: i_a <- (i_a * k + c_a(new)) mod k^M  (new symbol becomes the leading digit
    // when reading the address newest-first, i.e. the most significant base-k digit of the coordinate).
    // Equivalent to index_from_window for each window, but O(n*d) instead of O(n*d*M).
    const std::size_t k = grid.k(), d = grid.d(), side = pa.codec_.side();
    const std::size_t top = side / k; // weight of the newest digit
    std::vector<std::size_t> axis(d, 0);
    for (std::size_t t = 0; t < s.size(); ++t) {
        for (std::size_t a = 0; a < d; ++a) axis[a] = axis[a] / k + grid.axis_digit(s[t], a) * top;
        if (t + 1 >= order) {
            std::size_t flat = 0, mult = 1;
            for (std::size_t a = 0; a < d; ++a) { flat += axis[a] * mult; mult *= side; }
            pa.add(flat);
        }
    }
    return pa;
}

PatternArray PatternArray::from_points(const PointCloud& points, GridSpec grid, std::size_t order, std::size_t skip_first) {
    if (points.dim != grid.d()) throw CgrError("PatternArray::from_points: dimension mismatch");
    PatternArray pa(grid, order);
    const std::size_t skip = skip_first == std::size_t(-1) ? order - 1 : skip_first;
    for (std::size_t i = skip; i < points.size(); ++i) pa.add(pa.codec_.index_from_point(points.point(i)));
    return pa;
}

double PatternArray::percent(std::size_t index) const {
    return total_ ? 100.0 * static_cast<double>(counts_.at(index)) / static_cast<double>(total_) : 0.0;
}

std::vector<double> PatternArray::percentages() const {
    std::vector<double> p(counts_.size(), 0.0);
    if (!total_) return p;
    for (std::size_t i = 0; i < counts_.size(); ++i)
        p[i] = 100.0 * static_cast<double>(counts_[i]) / static_cast<double>(total_);
    return p;
}

std::uint64_t PatternArray::count_of_pattern(std::span<const Symbol> oldest_first) const {
    return counts_.at(codec_.index_from_window(oldest_first));
}

std::uint64_t PatternArray::count_of_address(const std::string& address) const {
    return counts_.at(codec_.index_from_address(codec_.parse(address)));
}

void PatternArray::add(std::size_t index, std::uint64_t n) {
    counts_.at(index) += n;
    total_ += n;
}

PatternArray PatternArray::coarsen() const {
    if (order() < 2) throw CgrError("PatternArray::coarsen: order must be >= 2");
    PatternArray out(grid(), order() - 1);
    const std::size_t k = grid().k();
    std::vector<std::size_t> axes;
    for (std::size_t i = 0; i < counts_.size(); ++i) {
        if (!counts_[i]) continue;
        axes = codec_.axis_indices(i);
        std::size_t flat = 0, mult = 1;
        for (std::size_t a = 0; a < axes.size(); ++a) { flat += (axes[a] / k) * mult; mult *= out.codec_.side(); }
        out.add(flat, counts_[i]);
    }
    return out;
}

std::size_t PatternArray::empty_cells() const {
    return static_cast<std::size_t>(std::count(counts_.begin(), counts_.end(), std::uint64_t{0}));
}

} // namespace cgr
