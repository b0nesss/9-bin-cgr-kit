#pragma once
// PatternArray: the PC plot / PC array of order M as numbers.
// counts[i] = how many times the pattern of box i occurred; percent(i) = 100*counts/total.
// Works for any square GridSpec(k): 4, 9, 16 ... bins.

#include "cgr/analysis/address.hpp"

#include <cstdint>
#include <vector>

namespace cgr {

class PatternArray {
public:
    PatternArray(GridSpec grid, std::size_t order);

    /// Count every window of `order` consecutive symbols (exact, no geometry).
    static PatternArray from_symbols(const SymbolSequence& seq, GridSpec grid, std::size_t order);

    /// Count chaos-game points, skipping the first order-1 (whose boxes still depend on the start point).
    static PatternArray from_points(const PointCloud& points, GridSpec grid, std::size_t order,
                                    std::size_t skip_first = std::size_t(-1));

    [[nodiscard]] const AddressCodec& codec() const noexcept { return codec_; }
    [[nodiscard]] const GridSpec& grid() const noexcept { return codec_.grid(); }
    [[nodiscard]] std::size_t order() const noexcept { return codec_.order(); }
    [[nodiscard]] std::size_t cells() const noexcept { return counts_.size(); }
    [[nodiscard]] std::uint64_t total() const noexcept { return total_; }

    [[nodiscard]] std::uint64_t count(std::size_t index) const { return counts_.at(index); }
    [[nodiscard]] const std::vector<std::uint64_t>& counts() const noexcept { return counts_; }
    [[nodiscard]] double percent(std::size_t index) const;
    [[nodiscard]] std::vector<double> percentages() const;   ///< sums to 100 (or all 0 if empty)

    /// Count of a pattern given oldest-first, e.g. {4,1,2}.
    [[nodiscard]] std::uint64_t count_of_pattern(std::span<const Symbol> oldest_first) const;
    /// Count of a box given by its address text, e.g. "214".
    [[nodiscard]] std::uint64_t count_of_address(const std::string& address) const;

    void add(std::size_t index, std::uint64_t n = 1);

    /// Same data at order-1 (forget the oldest symbol of each pattern).
    [[nodiscard]] PatternArray coarsen() const;

    /// Number of empty boxes.
    [[nodiscard]] std::size_t empty_cells() const;

private:
    AddressCodec codec_;
    std::vector<std::uint64_t> counts_;
    std::uint64_t total_ = 0;
};

} // namespace cgr
