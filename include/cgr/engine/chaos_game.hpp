#pragma once
// The "player": plays the chaos game. A Driver decides which map to apply at each step
// (from data, or at random); the ChaosGame applies it and records the points.

#include "cgr/ifs/ifs.hpp"

#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace cgr {

/// Chooses the next map index (0-based); std::nullopt means "stop".
class Driver {
public:
    virtual ~Driver() = default;
    [[nodiscard]] virtual std::optional<std::size_t> next(Rng& rng) = 0;
};

/// Data-driven (the "driven IFS"/CGR): symbol s selects map s-1.
class SequenceDriver final : public Driver {
public:
    explicit SequenceDriver(const SymbolSequence& sequence);
    [[nodiscard]] std::optional<std::size_t> next(Rng& rng) override;

private:
    const SymbolSequence* seq_;
    std::size_t pos_ = 0;
};

/// Classic random chaos game: `steps` random choices, optionally weighted.
class RandomDriver final : public Driver {
public:
    RandomDriver(std::size_t maps, std::size_t steps, std::vector<double> weights = {});
    [[nodiscard]] std::optional<std::size_t> next(Rng& rng) override;

private:
    std::size_t steps_, done_ = 0;
    std::discrete_distribution<std::size_t> dist_;
};

struct ChaosGameOptions {
    std::size_t skip = 0;   ///< do not record the first `skip` points (transient)
};

class ChaosGame {
public:
    explicit ChaosGame(ChaosGameOptions options = {}) : options_(options) {}

    /// Play and store all recorded points.
    [[nodiscard]] PointCloud run(const IteratedFunctionSystem& ifs, Driver& driver, Rng& rng) const;

    /// Play and hand each recorded point to a callback (no storage; good for huge inputs).
    void stream(const IteratedFunctionSystem& ifs, Driver& driver, Rng& rng,
                const std::function<void(std::span<const double>)>& visit) const;

    /// Convenience: drive a GridIFS with a symbol sequence.
    [[nodiscard]] PointCloud play(const GridIFS& ifs, const SymbolSequence& seq) const;

private:
    ChaosGameOptions options_;
};

} // namespace cgr
