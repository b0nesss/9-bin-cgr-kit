#include "cgr/data/dataset.hpp"

#include <algorithm>
#include <cstdio>

namespace cgr {

double Record::number(const std::string& field) const {
    auto it = numeric.find(field);
    if (it == numeric.end()) throw CgrError("Record: missing numeric field '" + field + "'");
    return it->second;
}

const std::string& Record::label(const std::string& field) const {
    auto it = text.find(field);
    if (it == text.end()) throw CgrError("Record: missing text field '" + field + "'");
    return it->second;
}

std::optional<double> Record::try_number(const std::string& field) const {
    auto it = numeric.find(field);
    if (it == numeric.end()) return std::nullopt;
    return it->second;
}

void Dataset::sort_by_time() {
    std::stable_sort(records.begin(), records.end(),
                     [](const Record& a, const Record& b) { return a.time < b.time; });
}

std::vector<double> Dataset::column(const std::string& field) const {
    std::vector<double> out;
    out.reserve(records.size());
    for (const auto& r : records) out.push_back(r.number(field));
    return out;
}

Dataset Dataset::slice(std::size_t begin, std::size_t end) const {
    if (begin > end || end > records.size()) throw CgrError("Dataset::slice: bad range");
    Dataset out;
    out.records.assign(records.begin() + static_cast<std::ptrdiff_t>(begin),
                       records.begin() + static_cast<std::ptrdiff_t>(end));
    return out;
}

namespace {
// Days since 1970-01-01 for a proleptic Gregorian date (Howard Hinnant's algorithm).
long long days_from_civil(long long y, unsigned m, unsigned d) {
    y -= m <= 2;
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long long>(doe) - 719468;
}
} // namespace

std::optional<double> parse_iso_time(const std::string& s) {
    int y = 0, mo = 0, d = 0, h = 0, mi = 0;
    double sec = 0.0;
    char sep1 = 0, sep2 = 0;
    // Date part (accept '-' or '/').
    int n = std::sscanf(s.c_str(), "%d%c%d%c%d", &y, &sep1, &mo, &sep2, &d);
    if (n != 5 || (sep1 != '-' && sep1 != '/') || sep2 != sep1) return std::nullopt;
    if (mo < 1 || mo > 12 || d < 1 || d > 31) return std::nullopt;
    // Optional time part after 'T' or ' '.
    auto pos = s.find_first_of("T ");
    if (pos != std::string::npos) {
        int m2 = std::sscanf(s.c_str() + pos + 1, "%d:%d:%lf", &h, &mi, &sec);
        if (m2 < 2) return std::nullopt;
    }
    const long long days = days_from_civil(y, static_cast<unsigned>(mo), static_cast<unsigned>(d));
    return static_cast<double>(days) * 86400.0 + h * 3600.0 + mi * 60.0 + sec;
}

} // namespace cgr
