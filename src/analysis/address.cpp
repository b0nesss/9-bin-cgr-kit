#include "cgr/analysis/address.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace cgr {

AddressCodec::AddressCodec(GridSpec grid, std::size_t order) : grid_(grid), order_(order) {
    if (order_ < 1) throw CgrError("AddressCodec: order must be >= 1");
    side_ = ipow(grid_.k(), order_);
    cells_ = ipow(side_, grid_.d());
    if (cells_ > (std::size_t{1} << 31))
        throw CgrError("AddressCodec: k^(d*order) is too large; use a lower order");
}

std::size_t AddressCodec::index_from_address(std::span<const Symbol> address) const {
    if (address.size() != order_) throw CgrError("AddressCodec: address length must equal the order");
    const std::size_t k = grid_.k(), d = grid_.d();
    std::size_t flat = 0, axis_mult = 1;
    for (std::size_t a = 0; a < d; ++a) {
        std::size_t idx = 0;
        for (std::size_t j = 0; j < order_; ++j) idx = idx * k + grid_.axis_digit(address[j], a);
        flat += idx * axis_mult;
        axis_mult *= side_;
    }
    return flat;
}

std::size_t AddressCodec::index_from_window(std::span<const Symbol> window) const {
    if (window.size() != order_) throw CgrError("AddressCodec: window length must equal the order");
    std::vector<Symbol> address(window.rbegin(), window.rend());
    return index_from_address(address);
}

std::size_t AddressCodec::index_from_point(std::span<const double> point) const {
    if (point.size() != grid_.d()) throw CgrError("AddressCodec: point has wrong dimension");
    std::size_t flat = 0, axis_mult = 1;
    for (std::size_t a = 0; a < grid_.d(); ++a) {
        double x = std::clamp(point[a], 0.0, 1.0);
        auto idx = static_cast<std::size_t>(std::floor(x * static_cast<double>(side_)));
        idx = std::min(idx, side_ - 1);
        flat += idx * axis_mult;
        axis_mult *= side_;
    }
    return flat;
}

std::vector<std::size_t> AddressCodec::axis_indices(std::size_t index) const {
    if (index >= cells_) throw CgrError("AddressCodec: index out of range");
    std::vector<std::size_t> out(grid_.d());
    for (std::size_t a = 0; a < grid_.d(); ++a) {
        out[a] = index % side_;
        index /= side_;
    }
    return out;
}

std::vector<Symbol> AddressCodec::address_of(std::size_t index) const {
    const std::size_t k = grid_.k(), d = grid_.d();
    auto axes = axis_indices(index);
    std::vector<Symbol> address(order_);
    std::vector<std::size_t> cell(d);
    for (std::size_t j = 0; j < order_; ++j) {
        const std::size_t shift = ipow(k, order_ - 1 - j);
        for (std::size_t a = 0; a < d; ++a) cell[a] = (axes[a] / shift) % k;
        address[j] = grid_.label_of(cell);
    }
    return address;
}

std::vector<Symbol> AddressCodec::pattern_of(std::size_t index) const {
    auto a = address_of(index);
    std::reverse(a.begin(), a.end());
    return a;
}

std::string AddressCodec::to_string(std::span<const Symbol> digits) const {
    const bool compact = grid_.bins() <= 9;
    std::ostringstream os;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (!compact && i) os << '.';
        os << digits[i];
    }
    return os.str();
}

std::string AddressCodec::address_string(std::size_t index) const { return to_string(address_of(index)); }

std::vector<Symbol> AddressCodec::parse(const std::string& text) const {
    std::vector<Symbol> out;
    if (text.find('.') != std::string::npos || grid_.bins() > 9) {
        std::stringstream ss(text);
        std::string part;
        while (std::getline(ss, part, '.')) out.push_back(static_cast<Symbol>(std::stoul(part)));
    } else {
        for (char c : text) {
            if (c < '1' || c > '9') throw CgrError("AddressCodec::parse: bad digit in '" + text + "'");
            out.push_back(static_cast<Symbol>(c - '0'));
        }
    }
    for (Symbol s : out)
        if (s < 1 || s > grid_.bins()) throw CgrError("AddressCodec::parse: label out of range in '" + text + "'");
    return out;
}

} // namespace cgr
