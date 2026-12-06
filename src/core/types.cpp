#include "cgr/core/types.hpp"

#include <limits>
#include <string>

namespace cgr {

void SymbolSequence::validate() const {
    if (alphabet == 0) throw CgrError("SymbolSequence: alphabet must be > 0");
    for (std::size_t i = 0; i < symbols.size(); ++i) {
        if (symbols[i] < 1 || symbols[i] > alphabet)
            throw CgrError("SymbolSequence: symbol " + std::to_string(symbols[i]) + " at position " +
                           std::to_string(i) + " is outside 1.." + std::to_string(alphabet));
    }
}

std::vector<double> SymbolSequence::frequencies() const {
    std::vector<double> f(alphabet, 0.0);
    if (symbols.empty()) return f;
    for (Symbol s : symbols) {
        if (s >= 1 && s <= alphabet) f[s - 1] += 1.0;
    }
    for (double& v : f) v /= static_cast<double>(symbols.size());
    return f;
}

SymbolSequence SymbolSequence::slice(std::size_t begin, std::size_t end) const {
    if (begin > end || end > symbols.size()) throw CgrError("SymbolSequence::slice: bad range");
    SymbolSequence out;
    out.alphabet = alphabet;
    out.symbols.assign(symbols.begin() + static_cast<std::ptrdiff_t>(begin),
                       symbols.begin() + static_cast<std::ptrdiff_t>(end));
    return out;
}

std::size_t ipow(std::size_t base, std::size_t exp) {
    std::size_t r = 1;
    for (std::size_t i = 0; i < exp; ++i) {
        if (base != 0 && r > std::numeric_limits<std::size_t>::max() / base)
            throw CgrError("ipow: overflow computing " + std::to_string(base) + "^" + std::to_string(exp));
        r *= base;
    }
    return r;
}

} // namespace cgr
