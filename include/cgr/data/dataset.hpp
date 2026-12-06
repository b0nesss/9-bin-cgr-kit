#pragma once
// Generic, application-independent tabular data: each record has a time plus named
// numeric and text fields. Applications (earthquakes, prices, weather...) just fill these.

#include "cgr/core/types.hpp"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace cgr {

struct Record {
    double time = 0.0;                          ///< seconds (or any monotonic unit) used for ordering
    std::map<std::string, double> numeric;      ///< numeric fields, e.g. "depth" -> 27.4
    std::map<std::string, std::string> text;    ///< text fields, e.g. "zone" -> "NEH"

    [[nodiscard]] double number(const std::string& field) const;          ///< throws if missing
    [[nodiscard]] const std::string& label(const std::string& field) const; ///< throws if missing
    [[nodiscard]] std::optional<double> try_number(const std::string& field) const;
};

class Dataset {
public:
    std::vector<Record> records;

    [[nodiscard]] std::size_t size() const noexcept { return records.size(); }
    [[nodiscard]] bool empty() const noexcept { return records.empty(); }

    /// Stable sort by time (ties keep file order), as required before building a sequence.
    void sort_by_time();

    /// All values of a numeric field (throws if any record lacks it).
    [[nodiscard]] std::vector<double> column(const std::string& field) const;

    /// Keep only records for which keep(record) is true.
    template <typename Pred>
    [[nodiscard]] Dataset filter(Pred keep) const {
        Dataset out;
        for (const auto& r : records)
            if (keep(r)) out.records.push_back(r);
        return out;
    }

    /// Records [begin, end).
    [[nodiscard]] Dataset slice(std::size_t begin, std::size_t end) const;
};

/// Parse "YYYY-MM-DD", "YYYY-MM-DDTHH:MM:SS(.fff)(Z)" or "YYYY/MM/DD HH:MM:SS" into seconds since 1970-01-01 UTC.
std::optional<double> parse_iso_time(const std::string& s);

} // namespace cgr
