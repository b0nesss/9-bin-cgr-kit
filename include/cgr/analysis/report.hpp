#pragma once
// Pattern statistics: most/least frequent patterns, forbidden (empty) boxes,
// and observed vs. expected frequencies under an "independent symbols" baseline.

#include "cgr/analysis/pattern_array.hpp"

#include <string>
#include <vector>

namespace cgr {

struct PatternStat {
    std::size_t index = 0;            ///< flat box index
    std::string address;              ///< newest-first, as in the papers' tables (e.g. "214")
    std::string pattern;              ///< oldest-first, i.e. the order events happened (e.g. "412")
    std::uint64_t count = 0;
    double percent = 0.0;
    double expected_percent = 0.0;    ///< if symbols were independent with the observed frequencies
    double expected_count = 0.0;
    double ratio = 0.0;               ///< observed / expected (1 = as expected; >1 preferred; <1 avoided)
    double p_if_empty = 1.0;          ///< chance of seeing 0 by luck = exp(-expected_count) (Poisson)
};

class PatternReport {
public:
    /// `symbol_probabilities[i]` is the probability of symbol i+1 (e.g. SymbolSequence::frequencies()).
    PatternReport(const PatternArray& array, std::vector<double> symbol_probabilities);

    [[nodiscard]] const std::vector<PatternStat>& all() const noexcept { return stats_; }
    [[nodiscard]] std::vector<PatternStat> most_frequent(std::size_t n) const;
    [[nodiscard]] std::vector<PatternStat> least_frequent(std::size_t n, bool include_empty = false) const;
    /// Empty boxes, most "surprising" first. `min_expected` filters out boxes that are empty
    /// simply because they were unlikely anyway (expected count below this).
    [[nodiscard]] std::vector<PatternStat> forbidden(double min_expected = 0.0) const;
    [[nodiscard]] std::vector<PatternStat> most_over_represented(std::size_t n, double min_expected = 5.0) const;
    [[nodiscard]] std::vector<PatternStat> most_under_represented(std::size_t n, double min_expected = 5.0) const;

private:
    std::vector<PatternStat> stats_;
};

} // namespace cgr
