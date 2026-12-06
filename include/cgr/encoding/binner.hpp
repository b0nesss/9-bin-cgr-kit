#pragma once
// Binner: turns one numeric value into a level 0..levels()-1.
// Polymorphic so applications can plug in any rule; the toolkit never assumes a specific one.

#include "cgr/core/types.hpp"

#include <memory>
#include <span>
#include <string>
#include <vector>

namespace cgr {

class Binner {
public:
    virtual ~Binner() = default;

    /// Learn parameters from data (e.g. min/max or quantiles). Default: nothing to learn.
    virtual void fit(std::span<const double> /*values*/) {}

    /// Number of levels this binner produces.
    [[nodiscard]] virtual std::size_t levels() const = 0;

    /// Level (0-based) of a value. Must be called after fit() for data-driven binners.
    [[nodiscard]] virtual std::size_t assign(double value) const = 0;

    /// Human-readable description, e.g. "quantile(3)".
    [[nodiscard]] virtual std::string name() const = 0;

    /// Upper edges between levels (levels()-1 values) once fitted; used for reports.
    [[nodiscard]] virtual std::vector<double> edges() const = 0;

    [[nodiscard]] virtual std::unique_ptr<Binner> clone() const = 0;
};

/// Equal-width bins between min and max (learned from data unless fixed).
class EqualWidthBinner final : public Binner {
public:
    explicit EqualWidthBinner(std::size_t levels);
    EqualWidthBinner(std::size_t levels, double min, double max); ///< fixed range, fit() does nothing
    void fit(std::span<const double> values) override;
    [[nodiscard]] std::size_t levels() const override { return levels_; }
    [[nodiscard]] std::size_t assign(double value) const override;
    [[nodiscard]] std::string name() const override;
    [[nodiscard]] std::vector<double> edges() const override;
    [[nodiscard]] std::unique_ptr<Binner> clone() const override { return std::make_unique<EqualWidthBinner>(*this); }

private:
    std::size_t levels_;
    double min_ = 0.0, max_ = 1.0;
    bool fixed_ = false, fitted_ = false;
};

/// Equal-count bins: each level receives about the same number of values.
class QuantileBinner final : public Binner {
public:
    explicit QuantileBinner(std::size_t levels);
    void fit(std::span<const double> values) override;
    [[nodiscard]] std::size_t levels() const override { return levels_; }
    [[nodiscard]] std::size_t assign(double value) const override;
    [[nodiscard]] std::string name() const override;
    [[nodiscard]] std::vector<double> edges() const override { return edges_; }
    [[nodiscard]] std::unique_ptr<Binner> clone() const override { return std::make_unique<QuantileBinner>(*this); }

private:
    std::size_t levels_;
    std::vector<double> edges_;
    bool fitted_ = false;
};

/// User-defined edges, e.g. depth {10,20,30} -> (-inf,10] (10,20] (20,30] (30,inf).
/// Upper edges are inclusive, matching "0 < d <= 10" in the source papers.
class ThresholdBinner final : public Binner {
public:
    explicit ThresholdBinner(std::vector<double> edges);
    [[nodiscard]] std::size_t levels() const override { return edges_.size() + 1; }
    [[nodiscard]] std::size_t assign(double value) const override;
    [[nodiscard]] std::string name() const override;
    [[nodiscard]] std::vector<double> edges() const override { return edges_; }
    [[nodiscard]] std::unique_ptr<Binner> clone() const override { return std::make_unique<ThresholdBinner>(*this); }

private:
    std::vector<double> edges_;
};

} // namespace cgr
