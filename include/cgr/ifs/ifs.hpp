#pragma once
// The "rulebook": an Iterated Function System is a set of contraction maps.
//
//   GridIFS(k)     : the multi-bin maps used for data analysis,  T_c(P) = (P + c) / k on the square.
//                    k=2 -> the papers' 4-bin square;  k=3 -> the nine-bin rules.
//                    The k*k copies tile the unit square exactly, so
//                    random input fills it uniformly and box addresses are well defined.
//   AffineIFS      : any set of affine maps (Sierpinski triangle, fern, ...). Useful for
//                    teaching, demos and testing the engine; not used for box addresses.

#include "cgr/core/grid.hpp"

#include <span>
#include <string>
#include <vector>

namespace cgr {

class IteratedFunctionSystem {
public:
    virtual ~IteratedFunctionSystem() = default;
    [[nodiscard]] virtual std::size_t dimension() const = 0;
    [[nodiscard]] virtual std::size_t size() const = 0;               ///< number of maps
    /// Apply map `index` (0-based) to point p in place.
    virtual void apply(std::size_t index, std::span<double> p) const = 0;
    [[nodiscard]] virtual std::string name() const = 0;
    /// Where the chaos game starts. Default: centre of the unit square.
    [[nodiscard]] virtual std::vector<double> start_point() const {
        return std::vector<double>(dimension(), 0.5);
    }
};

class GridIFS final : public IteratedFunctionSystem {
public:
    explicit GridIFS(GridSpec grid);
    explicit GridIFS(std::size_t k) : GridIFS(GridSpec(k)) {}

    [[nodiscard]] std::size_t dimension() const override { return grid_.d(); }
    [[nodiscard]] std::size_t size() const override { return grid_.bins(); }
    void apply(std::size_t index, std::span<double> p) const override;
    [[nodiscard]] std::string name() const override;
    [[nodiscard]] const GridSpec& grid() const noexcept { return grid_; }

    /// Apply the map for a 1-based symbol label.
    void apply_symbol(Symbol label, std::span<double> p) const { apply(label - 1, p); }

private:
    GridSpec grid_;
    std::vector<double> offsets_; ///< flat: offsets_[i*d + a] = c_a(i) / k
};

/// One affine map p' = A p + b (A stored row-major, d x d).
struct AffineMap {
    std::vector<double> matrix;
    std::vector<double> offset;
};

class AffineIFS final : public IteratedFunctionSystem {
public:
    AffineIFS(std::size_t dimension, std::vector<AffineMap> maps, std::string name = "affine");
    [[nodiscard]] std::size_t dimension() const override { return dim_; }
    [[nodiscard]] std::size_t size() const override { return maps_.size(); }
    void apply(std::size_t index, std::span<double> p) const override;
    [[nodiscard]] std::string name() const override { return name_; }

    /// "Move a fraction `ratio` of the way toward each vertex": polygon chaos games in 2D.
    static AffineIFS toward_points(const std::vector<std::vector<double>>& points, double ratio, std::string name);
    static AffineIFS sierpinski_triangle();
    static AffineIFS regular_polygon(std::size_t corners, double ratio);
    static AffineIFS barnsley_fern();

private:
    std::size_t dim_;
    std::vector<AffineMap> maps_;
    std::string name_;
    mutable std::vector<double> scratch_;
};

} // namespace cgr
