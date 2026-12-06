#pragma once
// SimilarityMeasure: compares two PC arrays of the same grid and order.
// ProximityIndex is the measure introduced in the source papers.

#include "cgr/analysis/pattern_array.hpp"

#include <memory>
#include <string>
#include <vector>

namespace cgr {

class SimilarityMeasure {
public:
    virtual ~SimilarityMeasure() = default;
    /// Distance-like value: 0 means identical.
    [[nodiscard]] virtual double compare(const PatternArray& a, const PatternArray& b) const = 0;
    [[nodiscard]] virtual std::string name() const = 0;

protected:
    static void check_compatible(const PatternArray& a, const PatternArray& b);
};

/// PI = sum of positive entries of (A% - B%) = half the L1 distance. Range 0..100, symmetric.
class ProximityIndex final : public SimilarityMeasure {
public:
    [[nodiscard]] double compare(const PatternArray& a, const PatternArray& b) const override;
    [[nodiscard]] std::string name() const override { return "proximity_index"; }
};

/// Euclidean (L2) distance between the percentage arrays.
class EuclideanDistance final : public SimilarityMeasure {
public:
    [[nodiscard]] double compare(const PatternArray& a, const PatternArray& b) const override;
    [[nodiscard]] std::string name() const override { return "euclidean"; }
};

/// Hellinger distance between the two frequency distributions (0..1); less sensitive to rare boxes.
class HellingerDistance final : public SimilarityMeasure {
public:
    [[nodiscard]] double compare(const PatternArray& a, const PatternArray& b) const override;
    [[nodiscard]] std::string name() const override { return "hellinger"; }
};

/// Pairwise matrix: m[i][j] = measure(arrays[i], arrays[j]).
std::vector<std::vector<double>> similarity_matrix(const std::vector<PatternArray>& arrays,
                                                   const SimilarityMeasure& measure);

} // namespace cgr
