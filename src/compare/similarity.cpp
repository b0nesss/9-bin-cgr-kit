#include "cgr/compare/similarity.hpp"

#include <cmath>

namespace cgr {

void SimilarityMeasure::check_compatible(const PatternArray& a, const PatternArray& b) {
    if (!(a.grid() == b.grid()) || a.order() != b.order())
        throw CgrError("SimilarityMeasure: arrays must have the same grid size k and order");
}

double ProximityIndex::compare(const PatternArray& a, const PatternArray& b) const {
    check_compatible(a, b);
    auto pa = a.percentages(), pb = b.percentages();
    double pi = 0.0;
    for (std::size_t i = 0; i < pa.size(); ++i) {
        double t = pa[i] - pb[i];
        if (t > 0) pi += t;
    }
    return pi;
}

double EuclideanDistance::compare(const PatternArray& a, const PatternArray& b) const {
    check_compatible(a, b);
    auto pa = a.percentages(), pb = b.percentages();
    double s = 0.0;
    for (std::size_t i = 0; i < pa.size(); ++i) s += (pa[i] - pb[i]) * (pa[i] - pb[i]);
    return std::sqrt(s);
}

double HellingerDistance::compare(const PatternArray& a, const PatternArray& b) const {
    check_compatible(a, b);
    auto pa = a.percentages(), pb = b.percentages();
    double s = 0.0;
    for (std::size_t i = 0; i < pa.size(); ++i) {
        double d = std::sqrt(pa[i] / 100.0) - std::sqrt(pb[i] / 100.0);
        s += d * d;
    }
    return std::sqrt(s / 2.0);
}

std::vector<std::vector<double>> similarity_matrix(const std::vector<PatternArray>& arrays,
                                                   const SimilarityMeasure& measure) {
    const std::size_t n = arrays.size();
    std::vector<std::vector<double>> m(n, std::vector<double>(n, 0.0));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i + 1; j < n; ++j) m[i][j] = m[j][i] = measure.compare(arrays[i], arrays[j]);
    return m;
}

} // namespace cgr
