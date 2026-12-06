#include "cgr/analysis/report.hpp"

#include <algorithm>
#include <cmath>

namespace cgr {

PatternReport::PatternReport(const PatternArray& array, std::vector<double> probs) {
    const auto& codec = array.codec();
    if (probs.size() > array.grid().bins()) throw CgrError("PatternReport: too many symbol probabilities");
    probs.resize(array.grid().bins(), 0.0); // unused labels have probability 0
    const double total = static_cast<double>(array.total());
    stats_.reserve(array.cells());
    for (std::size_t i = 0; i < array.cells(); ++i) {
        PatternStat s;
        s.index = i;
        auto addr = codec.address_of(i);
        s.address = codec.to_string(addr);
        std::vector<Symbol> pat(addr.rbegin(), addr.rend());
        s.pattern = codec.to_string(pat);
        s.count = array.count(i);
        s.percent = array.percent(i);
        double p = 1.0;
        for (Symbol sym : addr) p *= probs[sym - 1];
        s.expected_percent = 100.0 * p;
        s.expected_count = p * total;
        s.ratio = s.expected_count > 0 ? static_cast<double>(s.count) / s.expected_count : 0.0;
        s.p_if_empty = std::exp(-s.expected_count);
        stats_.push_back(std::move(s));
    }
}

std::vector<PatternStat> PatternReport::most_frequent(std::size_t n) const {
    auto v = stats_;
    std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.count > b.count; });
    if (v.size() > n) v.resize(n);
    return v;
}

std::vector<PatternStat> PatternReport::least_frequent(std::size_t n, bool include_empty) const {
    std::vector<PatternStat> v;
    for (const auto& s : stats_)
        if (include_empty || s.count > 0) v.push_back(s);
    std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.count < b.count; });
    if (v.size() > n) v.resize(n);
    return v;
}

std::vector<PatternStat> PatternReport::forbidden(double min_expected) const {
    std::vector<PatternStat> v;
    for (const auto& s : stats_)
        if (s.count == 0 && s.expected_count >= min_expected) v.push_back(s);
    std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.expected_count > b.expected_count; });
    return v;
}

std::vector<PatternStat> PatternReport::most_over_represented(std::size_t n, double min_expected) const {
    std::vector<PatternStat> v;
    for (const auto& s : stats_)
        if (s.expected_count >= min_expected) v.push_back(s);
    std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.ratio > b.ratio; });
    if (v.size() > n) v.resize(n);
    return v;
}

std::vector<PatternStat> PatternReport::most_under_represented(std::size_t n, double min_expected) const {
    std::vector<PatternStat> v;
    for (const auto& s : stats_)
        if (s.expected_count >= min_expected) v.push_back(s);
    std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.ratio < b.ratio; });
    if (v.size() > n) v.resize(n);
    return v;
}

} // namespace cgr
