#pragma once
// Basic shared types: symbols, symbol sequences, point clouds, errors.

#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace cgr {

/// A symbol is a 1-based bin label (1 .. alphabet).
using Symbol = std::uint32_t;

/// Random engine used everywhere. Always seed it explicitly for reproducibility.
using Rng = std::mt19937_64;

/// Single exception type for the library.
class CgrError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/// A coarse-grained (binned) data sequence: symbols in time order.
struct SymbolSequence {
    std::size_t alphabet = 0;        ///< number of distinct symbols allowed (labels 1..alphabet)
    std::vector<Symbol> symbols;     ///< the sequence, oldest first

    [[nodiscard]] std::size_t size() const noexcept { return symbols.size(); }
    [[nodiscard]] bool empty() const noexcept { return symbols.empty(); }

    /// Throws CgrError if any symbol is outside 1..alphabet.
    void validate() const;

    /// Relative frequency of each symbol; index 0 holds symbol 1.
    [[nodiscard]] std::vector<double> frequencies() const;

    /// Copy of symbols [begin, end).
    [[nodiscard]] SymbolSequence slice(std::size_t begin, std::size_t end) const;
};

/// Points produced by the chaos game, stored flat: point i occupies coords[i*dim .. i*dim+dim).
struct PointCloud {
    std::size_t dim = 0;
    std::vector<double> coords;

    [[nodiscard]] std::size_t size() const noexcept { return dim ? coords.size() / dim : 0; }
    [[nodiscard]] std::span<const double> point(std::size_t i) const {
        return {coords.data() + i * dim, dim};
    }
};

/// Integer power with overflow protection (throws on overflow).
std::size_t ipow(std::size_t base, std::size_t exp);

} // namespace cgr
