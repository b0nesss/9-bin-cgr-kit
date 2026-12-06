#pragma once
// Surrogate testing: compare the real data with many fake sequences to judge which
// patterns (and which overall differences) are larger than chance would produce.

#include "cgr/compare/similarity.hpp"
#include "cgr/surrogate/surrogate.hpp"

#include <vector>

namespace cgr {

struct BoxSignificance {
    std::size_t index = 0;
    std::uint64_t observed = 0;
    double surrogate_mean = 0.0;
    double surrogate_sd = 0.0;
    double z = 0.0;          ///< (observed - mean) / sd  (0 if sd == 0)
    double p_high = 1.0;     ///< empirical P(surrogate >= observed): small => preferred pattern
    double p_low = 1.0;      ///< empirical P(surrogate <= observed): small => avoided pattern
};

struct SurrogateTestResult {
    std::string generator;
    std::size_t runs = 0;
    std::vector<BoxSignificance> boxes;
    double data_vs_surrogate_mean = 0.0;   ///< average distance real-vs-fake
    double data_vs_surrogate_sd = 0.0;
    double surrogate_vs_surrogate_mean = 0.0; ///< typical distance fake-vs-fake (the noise level)
    double surrogate_vs_surrogate_sd = 0.0;
};

SurrogateTestResult surrogate_test(const SymbolSequence& data, const SurrogateGenerator& generator,
                                   GridSpec grid, std::size_t order, std::size_t runs,
                                   const SimilarityMeasure& measure, Rng& rng);

} // namespace cgr
