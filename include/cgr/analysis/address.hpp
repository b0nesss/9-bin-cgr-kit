#pragma once
// Box addresses for an order-M grid over a square GridSpec(k).
//
// The box containing the chaos-game point after symbols s_1 .. s_t has the address
// (s_t, s_{t-1}, ..., s_{t-M+1}): the last M symbols, newest first ("read backwards").
// Each box also has a flat index 0 .. k^(d*M)-1 used for storage:
//   axis index  i_a = sum_j c_a(digit_j) * k^(M-1-j)   (digit_0 = newest symbol)
//   flat index      = sum_a i_a * (k^M)^a
// which is exactly floor(k^M * x_a) for the geometric point, so symbol counting and
// point counting give identical results.

#include "cgr/core/grid.hpp"

#include <span>
#include <string>
#include <vector>

namespace cgr {

class AddressCodec {
public:
    AddressCodec(GridSpec grid, std::size_t order);

    [[nodiscard]] const GridSpec& grid() const noexcept { return grid_; }
    [[nodiscard]] std::size_t order() const noexcept { return order_; }
    [[nodiscard]] std::size_t side() const noexcept { return side_; }    ///< k^M boxes per axis
    [[nodiscard]] std::size_t cells() const noexcept { return cells_; }  ///< k^(dM) boxes in total

    /// Flat index of the box reached after a window of M symbols given OLDEST FIRST.
    [[nodiscard]] std::size_t index_from_window(std::span<const Symbol> window_oldest_first) const;

    /// Flat index from an address (digits NEWEST FIRST, as printed in the papers' tables).
    [[nodiscard]] std::size_t index_from_address(std::span<const Symbol> address) const;

    /// Flat index of the box containing a geometric point in [0,1]^d.
    [[nodiscard]] std::size_t index_from_point(std::span<const double> point) const;

    /// Address digits (newest first) of a flat index.
    [[nodiscard]] std::vector<Symbol> address_of(std::size_t index) const;

    /// The pattern in chronological order (oldest first) = reversed address.
    [[nodiscard]] std::vector<Symbol> pattern_of(std::size_t index) const;

    /// Per-axis box indices of a flat index.
    [[nodiscard]] std::vector<std::size_t> axis_indices(std::size_t index) const;

    /// Address as text: "214" when all labels are single digits, otherwise "12.3.7".
    [[nodiscard]] std::string address_string(std::size_t index) const;
    [[nodiscard]] std::string to_string(std::span<const Symbol> digits) const;

    /// Parse "214" or "12.3.7" into digits.
    [[nodiscard]] std::vector<Symbol> parse(const std::string& text) const;

private:
    GridSpec grid_;
    std::size_t order_, side_, cells_;
};

} // namespace cgr
