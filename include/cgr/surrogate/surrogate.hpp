#pragma once
// Surrogate (fake) sequences, used to show that patterns in real data are not produced by chance.
// These generalise the proxy sequences of the Epicentre paper (Fig. 4 and Appendix 2).

#include "cgr/core/types.hpp"

#include <memory>
#include <string>
#include <vector>

namespace cgr {

class SurrogateGenerator {
public:
    virtual ~SurrogateGenerator() = default;
    [[nodiscard]] virtual SymbolSequence generate(std::size_t length, Rng& rng) const = 0;
    [[nodiscard]] virtual std::string name() const = 0;
};

/// Every symbol equally likely (Fig. 4b).
class UniformSurrogate final : public SurrogateGenerator {
public:
    explicit UniformSurrogate(std::size_t alphabet);
    [[nodiscard]] SymbolSequence generate(std::size_t length, Rng& rng) const override;
    [[nodiscard]] std::string name() const override { return "uniform"; }

private:
    std::size_t alphabet_;
};

/// A repeating cycle such as 1,2,3,4,1,2,3,4,... (Fig. 4c).
class PeriodicSurrogate final : public SurrogateGenerator {
public:
    PeriodicSurrogate(std::vector<Symbol> cycle, std::size_t alphabet);
    [[nodiscard]] SymbolSequence generate(std::size_t length, Rng& rng) const override;
    [[nodiscard]] std::string name() const override { return "periodic"; }

private:
    std::vector<Symbol> cycle_;
    std::size_t alphabet_;
};

/// Independent symbols with given probabilities (Fig. 4d / Appendix 2).
class WeightedSurrogate final : public SurrogateGenerator {
public:
    explicit WeightedSurrogate(std::vector<double> probabilities);
    static WeightedSurrogate matching(const SymbolSequence& reference);
    [[nodiscard]] SymbolSequence generate(std::size_t length, Rng& rng) const override;
    [[nodiscard]] std::string name() const override { return "weighted"; }

private:
    std::vector<double> probs_;
};

/// Random reordering of a reference sequence: keeps exact symbol counts, destroys order.
class ShuffleSurrogate final : public SurrogateGenerator {
public:
    explicit ShuffleSurrogate(SymbolSequence reference);
    [[nodiscard]] SymbolSequence generate(std::size_t length, Rng& rng) const override;
    [[nodiscard]] std::string name() const override { return "shuffle"; }

private:
    SymbolSequence ref_;
};

/// First-order Markov chain fitted to a reference: keeps pair statistics (what follows what),
/// destroys longer patterns. Tests whether order >= 3 patterns are more than pair effects.
class MarkovSurrogate final : public SurrogateGenerator {
public:
    explicit MarkovSurrogate(const SymbolSequence& reference);
    [[nodiscard]] SymbolSequence generate(std::size_t length, Rng& rng) const override;
    [[nodiscard]] std::string name() const override { return "markov1"; }

private:
    std::size_t alphabet_;
    std::vector<double> initial_;
    std::vector<std::vector<double>> transitions_;
};

} // namespace cgr
