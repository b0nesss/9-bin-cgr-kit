#pragma once
// GridSpec describes a multi-bin grid IFS layout on the unit SQUARE: k divisions per side, k*k bins
// (k=2 -> the papers' 4-bin square, k=3 -> the nine-bin square).
//
// Labels follow the convention used in the source papers and the nine-bin rules:
//   label = 1 + c_x + k*c_y   where c_x, c_y in {0..k-1} are the column and row of the cell.
// For k=2 this gives 1=(0,0) 2=(1,0) 3=(0,1) 4=(1,1)  (the papers' square).
// For k=3 this gives 1 2 3 on the bottom row, 4 5 6 in the middle and 7 8 9 on top.

#include "cgr/core/types.hpp"

#include <span>
#include <vector>

namespace cgr {

class GridSpec {
public:
    explicit GridSpec(std::size_t k);

    [[nodiscard]] std::size_t k() const noexcept { return k_; }
    /// Number of axes. Always 2: the toolkit works on the unit square only.
    [[nodiscard]] static constexpr std::size_t d() noexcept { return 2; }
    [[nodiscard]] std::size_t bins() const noexcept { return bins_; }

    /// Cell index of a label on one axis (0..k-1).
    [[nodiscard]] std::size_t axis_digit(Symbol label, std::size_t axis) const;

    /// All axis digits of a label.
    [[nodiscard]] std::vector<std::size_t> cell_of(Symbol label) const;

    /// Inverse of cell_of.
    [[nodiscard]] Symbol label_of(std::span<const std::size_t> cell) const;

    /// Fixed point ("anchor") of the map for this label: c / (k-1).
    [[nodiscard]] std::vector<double> anchor(Symbol label) const;

    friend bool operator==(const GridSpec&, const GridSpec&) = default;

private:
    void check_label(Symbol label) const;
    std::size_t k_;
    std::size_t bins_;
};

} // namespace cgr
