#include "cgr/surrogate/significance.hpp"

#include <cmath>
#include <optional>

namespace cgr {

namespace {
void mean_sd(const std::vector<double>& v, double& mean, double& sd) {
    mean = sd = 0.0;
    if (v.empty()) return;
    for (double x : v) mean += x;
    mean /= static_cast<double>(v.size());
    if (v.size() < 2) return;
    for (double x : v) sd += (x - mean) * (x - mean);
    sd = std::sqrt(sd / static_cast<double>(v.size() - 1));
}
} // namespace

SurrogateTestResult surrogate_test(const SymbolSequence& data, const SurrogateGenerator& generator,
                                   GridSpec grid, std::size_t order, std::size_t runs,
                                   const SimilarityMeasure& measure, Rng& rng) {
    if (runs < 2) throw CgrError("surrogate_test: need at least 2 runs");
    const PatternArray real = PatternArray::from_symbols(data, grid, order);
    const std::size_t cells = real.cells();

    std::vector<double> sum(cells, 0.0), sumsq(cells, 0.0);
    std::vector<std::size_t> ge(cells, 0), le(cells, 0);
    std::vector<double> d_real, d_pair;
    std::optional<PatternArray> previous;

    for (std::size_t r = 0; r < runs; ++r) {
        SymbolSequence fake = generator.generate(data.size(), rng);
        if (fake.alphabet > grid.bins()) throw CgrError("surrogate_test: surrogate alphabet exceeds grid bins");
        PatternArray pa = PatternArray::from_symbols(fake, grid, order);
        for (std::size_t i = 0; i < cells; ++i) {
            const double c = static_cast<double>(pa.count(i));
            sum[i] += c;
            sumsq[i] += c * c;
            if (pa.count(i) >= real.count(i)) ++ge[i];
            if (pa.count(i) <= real.count(i)) ++le[i];
        }
        d_real.push_back(measure.compare(real, pa));
        if (previous) d_pair.push_back(measure.compare(*previous, pa));
        previous = std::move(pa);
    }

    SurrogateTestResult res;
    res.generator = generator.name();
    res.runs = runs;
    res.boxes.resize(cells);
    const double n = static_cast<double>(runs);
    for (std::size_t i = 0; i < cells; ++i) {
        auto& b = res.boxes[i];
        b.index = i;
        b.observed = real.count(i);
        b.surrogate_mean = sum[i] / n;
        double var = (sumsq[i] - n * b.surrogate_mean * b.surrogate_mean) / (n - 1.0);
        b.surrogate_sd = var > 0 ? std::sqrt(var) : 0.0;
        b.z = b.surrogate_sd > 0 ? (static_cast<double>(b.observed) - b.surrogate_mean) / b.surrogate_sd : 0.0;
        b.p_high = (1.0 + static_cast<double>(ge[i])) / (n + 1.0);
        b.p_low = (1.0 + static_cast<double>(le[i])) / (n + 1.0);
    }
    mean_sd(d_real, res.data_vs_surrogate_mean, res.data_vs_surrogate_sd);
    mean_sd(d_pair, res.surrogate_vs_surrogate_mean, res.surrogate_vs_surrogate_sd);
    return res;
}

} // namespace cgr
