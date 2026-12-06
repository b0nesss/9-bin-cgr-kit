#include "cgr/core/grid.hpp"
#include "cgr/encoding/encoder.hpp"

#include <format>

namespace cgr {

// ---------------- NumericAttribute ----------------
NumericAttribute::NumericAttribute(std::string field, std::unique_ptr<Binner> binner)
    : field_(std::move(field)), binner_(std::move(binner)) {
    if (!binner_) throw CgrError("NumericAttribute: null binner");
}

NumericAttribute::NumericAttribute(const NumericAttribute& o) : field_(o.field_), binner_(o.binner_->clone()) {}

void NumericAttribute::fit(const Dataset& data) {
    auto col = data.column(field_);
    binner_->fit(col);
}

std::size_t NumericAttribute::level(const Record& r) const { return binner_->assign(r.number(field_)); }

std::string NumericAttribute::describe() const { return field_ + ": " + binner_->name(); }

// ---------------- CategoryAttribute ----------------
CategoryAttribute::CategoryAttribute(std::string field, std::vector<std::string> categories,
                                     std::optional<std::size_t> fallback)
    : field_(std::move(field)), categories_(std::move(categories)), fallback_(fallback) {
    if (categories_.empty()) throw CgrError("CategoryAttribute: no categories");
    if (fallback_ && *fallback_ >= categories_.size()) throw CgrError("CategoryAttribute: bad fallback");
}

std::size_t CategoryAttribute::level(const Record& r) const {
    const std::string* value = nullptr;
    std::string numeric_as_text;
    if (auto it = r.text.find(field_); it != r.text.end()) value = &it->second;
    else if (auto n = r.try_number(field_)) { numeric_as_text = std::format("{}", *n); value = &numeric_as_text; }
    if (value) {
        for (std::size_t i = 0; i < categories_.size(); ++i)
            if (categories_[i] == *value) return i;
    }
    if (fallback_) return *fallback_;
    throw CgrError("CategoryAttribute: value '" + (value ? *value : std::string("<missing>")) +
                   "' of field '" + field_ + "' is not in the category list");
}

std::string CategoryAttribute::describe() const {
    std::string s = field_ + ": categories(";
    for (std::size_t i = 0; i < categories_.size(); ++i) s += (i ? ", " : "") + categories_[i];
    return s + ")";
}

// ---------------- Encoder ----------------
SymbolSequence Encoder::encode_all(const Dataset& data) const {
    SymbolSequence seq;
    seq.alphabet = alphabet();
    seq.symbols.reserve(data.size());
    for (const auto& r : data.records) seq.symbols.push_back(encode(r));
    seq.validate();
    return seq;
}

// ---------------- ProductEncoder ----------------
ProductEncoder::ProductEncoder(std::vector<std::unique_ptr<AttributeCoder>> attributes)
    : attributes_(std::move(attributes)) {}

ProductEncoder& ProductEncoder::add(std::unique_ptr<AttributeCoder> attribute) {
    if (!attribute) throw CgrError("ProductEncoder: null attribute");
    attributes_.push_back(std::move(attribute));
    return *this;
}

void ProductEncoder::fit(const Dataset& data) {
    for (auto& a : attributes_) a->fit(data);
}

std::size_t ProductEncoder::alphabet() const {
    if (attributes_.empty()) throw CgrError("ProductEncoder: no attributes");
    std::size_t n = 1;
    for (const auto& a : attributes_) n *= a->levels();
    return n;
}

Symbol ProductEncoder::encode(const Record& r) const {
    std::size_t value = 0, mult = 1;
    for (const auto& a : attributes_) {
        value += a->level(r) * mult;
        mult *= a->levels();
    }
    return static_cast<Symbol>(value + 1);
}

std::string ProductEncoder::describe() const {
    std::string s = "product[";
    for (std::size_t i = 0; i < attributes_.size(); ++i) s += (i ? " | " : "") + attributes_[i]->describe();
    return s + "]";
}

bool ProductEncoder::axis_aligned(std::size_t k) const {
    if (attributes_.size() != GridSpec::d()) return false;
    for (const auto& a : attributes_)
        if (a->levels() != k) return false;
    return true;
}

// ---------------- FunctionEncoder ----------------
FunctionEncoder::FunctionEncoder(std::size_t alphabet, Fn fn, std::string description)
    : alphabet_(alphabet), fn_(std::move(fn)), description_(std::move(description)) {
    if (alphabet_ == 0) throw CgrError("FunctionEncoder: alphabet must be > 0");
    if (!fn_) throw CgrError("FunctionEncoder: empty function");
}

Symbol FunctionEncoder::encode(const Record& r) const {
    Symbol s = fn_(r);
    if (s < 1 || s > alphabet_) throw CgrError("FunctionEncoder: function returned out-of-range symbol");
    return s;
}

// ---------------- helpers ----------------
SymbolSequence encode_values(std::span<const double> values, Binner& binner, bool fit) {
    if (fit) binner.fit(values);
    SymbolSequence seq;
    seq.alphabet = binner.levels();
    seq.symbols.reserve(values.size());
    for (double v : values) seq.symbols.push_back(static_cast<Symbol>(binner.assign(v) + 1));
    return seq;
}

} // namespace cgr
