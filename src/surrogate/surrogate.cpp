#include "cgr/surrogate/surrogate.hpp"

#include <algorithm>
#include <numeric>

namespace cgr {

UniformSurrogate::UniformSurrogate(std::size_t alphabet) : alphabet_(alphabet) {
    if (alphabet == 0) throw CgrError("UniformSurrogate: alphabet must be > 0");
}

SymbolSequence UniformSurrogate::generate(std::size_t length, Rng& rng) const {
    std::uniform_int_distribution<Symbol> dist(1, static_cast<Symbol>(alphabet_));
    SymbolSequence s;
    s.alphabet = alphabet_;
    s.symbols.resize(length);
    for (auto& v : s.symbols) v = dist(rng);
    return s;
}

PeriodicSurrogate::PeriodicSurrogate(std::vector<Symbol> cycle, std::size_t alphabet)
    : cycle_(std::move(cycle)), alphabet_(alphabet) {
    if (cycle_.empty()) throw CgrError("PeriodicSurrogate: empty cycle");
    for (Symbol c : cycle_)
        if (c < 1 || c > alphabet_) throw CgrError("PeriodicSurrogate: cycle symbol out of range");
}

SymbolSequence PeriodicSurrogate::generate(std::size_t length, Rng& /*rng*/) const {
    SymbolSequence s;
    s.alphabet = alphabet_;
    s.symbols.resize(length);
    for (std::size_t i = 0; i < length; ++i) s.symbols[i] = cycle_[i % cycle_.size()];
    return s;
}

WeightedSurrogate::WeightedSurrogate(std::vector<double> probabilities) : probs_(std::move(probabilities)) {
    if (probs_.empty()) throw CgrError("WeightedSurrogate: no probabilities");
    double sum = std::accumulate(probs_.begin(), probs_.end(), 0.0);
    if (!(sum > 0)) throw CgrError("WeightedSurrogate: probabilities must sum to > 0");
}

WeightedSurrogate WeightedSurrogate::matching(const SymbolSequence& reference) {
    return WeightedSurrogate(reference.frequencies());
}

SymbolSequence WeightedSurrogate::generate(std::size_t length, Rng& rng) const {
    std::discrete_distribution<std::size_t> dist(probs_.begin(), probs_.end());
    SymbolSequence s;
    s.alphabet = probs_.size();
    s.symbols.resize(length);
    for (auto& v : s.symbols) v = static_cast<Symbol>(dist(rng) + 1);
    return s;
}

ShuffleSurrogate::ShuffleSurrogate(SymbolSequence reference) : ref_(std::move(reference)) {
    if (ref_.empty()) throw CgrError("ShuffleSurrogate: empty reference");
}

SymbolSequence ShuffleSurrogate::generate(std::size_t length, Rng& rng) const {
    SymbolSequence s = ref_;
    std::shuffle(s.symbols.begin(), s.symbols.end(), rng);
    if (length < s.symbols.size()) s.symbols.resize(length);
    else if (length > s.symbols.size()) throw CgrError("ShuffleSurrogate: cannot generate longer than the reference");
    return s;
}

MarkovSurrogate::MarkovSurrogate(const SymbolSequence& ref) : alphabet_(ref.alphabet) {
    ref.validate();
    if (ref.size() < 2) throw CgrError("MarkovSurrogate: reference too short");
    initial_ = ref.frequencies();
    transitions_.assign(alphabet_, std::vector<double>(alphabet_, 0.0));
    for (std::size_t i = 1; i < ref.size(); ++i) transitions_[ref.symbols[i - 1] - 1][ref.symbols[i] - 1] += 1.0;
    for (auto& row : transitions_) {
        double sum = std::accumulate(row.begin(), row.end(), 0.0);
        if (sum == 0) row = initial_;   // symbol never followed by anything: fall back to marginals
    }
}

SymbolSequence MarkovSurrogate::generate(std::size_t length, Rng& rng) const {
    SymbolSequence s;
    s.alphabet = alphabet_;
    s.symbols.reserve(length);
    if (!length) return s;
    std::vector<std::discrete_distribution<std::size_t>> rows;
    for (const auto& r : transitions_) rows.emplace_back(r.begin(), r.end());
    std::discrete_distribution<std::size_t> first(initial_.begin(), initial_.end());
    std::size_t cur = first(rng);
    s.symbols.push_back(static_cast<Symbol>(cur + 1));
    for (std::size_t i = 1; i < length; ++i) {
        cur = rows[cur](rng);
        s.symbols.push_back(static_cast<Symbol>(cur + 1));
    }
    return s;
}

} // namespace cgr
