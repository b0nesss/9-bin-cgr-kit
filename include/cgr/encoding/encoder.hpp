#pragma once
// Encoders turn a whole Record into one Symbol.
//
//   AttributeCoder : one field -> level (NumericAttribute uses a Binner, CategoryAttribute a name list)
//   Encoder        : record -> symbol 1..alphabet
//     ProductEncoder  combines several attributes (mixed radix). If every attribute has k levels and
//                     there are d of them, attribute a lines up exactly with grid axis a.
//     FunctionEncoder wraps any user function (e.g. "which tectonic zone is this lat/lon in?").

#include "cgr/data/dataset.hpp"
#include "cgr/encoding/binner.hpp"

#include <functional>
#include <optional>
#include <memory>
#include <string>
#include <vector>

namespace cgr {

class AttributeCoder {
public:
    virtual ~AttributeCoder() = default;
    virtual void fit(const Dataset& /*data*/) {}
    [[nodiscard]] virtual std::size_t levels() const = 0;
    [[nodiscard]] virtual std::size_t level(const Record& r) const = 0;
    [[nodiscard]] virtual std::string describe() const = 0;
    [[nodiscard]] virtual std::unique_ptr<AttributeCoder> clone() const = 0;
};

class NumericAttribute final : public AttributeCoder {
public:
    NumericAttribute(std::string field, std::unique_ptr<Binner> binner);
    NumericAttribute(const NumericAttribute& o);
    void fit(const Dataset& data) override;
    [[nodiscard]] std::size_t levels() const override { return binner_->levels(); }
    [[nodiscard]] std::size_t level(const Record& r) const override;
    [[nodiscard]] std::string describe() const override;
    [[nodiscard]] std::unique_ptr<AttributeCoder> clone() const override {
        return std::make_unique<NumericAttribute>(*this);
    }
    [[nodiscard]] const Binner& binner() const { return *binner_; }

private:
    std::string field_;
    std::unique_ptr<Binner> binner_;
};

class CategoryAttribute final : public AttributeCoder {
public:
    /// categories[i] -> level i. Unknown values throw (or map to `fallback` if given).
    CategoryAttribute(std::string field, std::vector<std::string> categories,
                      std::optional<std::size_t> fallback = std::nullopt);
    [[nodiscard]] std::size_t levels() const override { return categories_.size(); }
    [[nodiscard]] std::size_t level(const Record& r) const override;
    [[nodiscard]] std::string describe() const override;
    [[nodiscard]] std::unique_ptr<AttributeCoder> clone() const override {
        return std::make_unique<CategoryAttribute>(*this);
    }

private:
    std::string field_;
    std::vector<std::string> categories_;
    std::optional<std::size_t> fallback_;
};

class Encoder {
public:
    virtual ~Encoder() = default;
    virtual void fit(const Dataset& /*data*/) {}
    [[nodiscard]] virtual std::size_t alphabet() const = 0;
    [[nodiscard]] virtual Symbol encode(const Record& r) const = 0;
    [[nodiscard]] virtual std::string describe() const = 0;

    /// Encode every record (in dataset order) into a sequence.
    [[nodiscard]] SymbolSequence encode_all(const Dataset& data) const;
};

class ProductEncoder final : public Encoder {
public:
    ProductEncoder() = default;
    explicit ProductEncoder(std::vector<std::unique_ptr<AttributeCoder>> attributes);
    ProductEncoder& add(std::unique_ptr<AttributeCoder> attribute);

    void fit(const Dataset& data) override;
    [[nodiscard]] std::size_t alphabet() const override;
    [[nodiscard]] Symbol encode(const Record& r) const override;
    [[nodiscard]] std::string describe() const override;

    /// True when there are exactly 2 attributes with k levels each,
    /// i.e. the first attribute is the x-axis and the second the y-axis of a GridSpec(k).
    [[nodiscard]] bool axis_aligned(std::size_t k) const;

private:
    std::vector<std::unique_ptr<AttributeCoder>> attributes_;
};

class FunctionEncoder final : public Encoder {
public:
    using Fn = std::function<Symbol(const Record&)>;
    FunctionEncoder(std::size_t alphabet, Fn fn, std::string description = "function");
    [[nodiscard]] std::size_t alphabet() const override { return alphabet_; }
    [[nodiscard]] Symbol encode(const Record& r) const override;
    [[nodiscard]] std::string describe() const override { return description_; }

private:
    std::size_t alphabet_;
    Fn fn_;
    std::string description_;
};

/// Convenience: encode a plain list of numbers with one binner (no Dataset needed).
SymbolSequence encode_values(std::span<const double> values, Binner& binner, bool fit = true);

} // namespace cgr
