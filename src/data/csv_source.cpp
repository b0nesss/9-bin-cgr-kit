#include "cgr/data/data_source.hpp"

#include <charconv>
#include <fstream>
#include <unordered_map>

namespace cgr {

std::vector<std::string> split_csv_line(const std::string& line, char delimiter) {
    std::vector<std::string> cells;
    std::string cur;
    bool quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (quoted) {
            if (c == '"' && i + 1 < line.size() && line[i + 1] == '"') { cur += '"'; ++i; }
            else if (c == '"') quoted = false;
            else cur += c;
        } else if (c == '"') {
            quoted = true;
        } else if (c == delimiter) {
            cells.push_back(cur);
            cur.clear();
        } else if (c != '\r') {
            cur += c;
        }
    }
    cells.push_back(cur);
    return cells;
}

namespace {
std::string trim(const std::string& s) {
    auto b = s.find_first_not_of(" \t");
    if (b == std::string::npos) return {};
    auto e = s.find_last_not_of(" \t");
    return s.substr(b, e - b + 1);
}

std::optional<double> to_number(const std::string& s) {
    if (s.empty()) return std::nullopt;
    double v = 0.0;
    const char* first = s.data();
    const char* last = s.data() + s.size();
    if (*first == '+') ++first;
    auto [ptr, ec] = std::from_chars(first, last, v);
    if (ec != std::errc() || ptr != last) return std::nullopt;
    return v;
}
} // namespace

CsvSource::CsvSource(std::filesystem::path path, CsvOptions options)
    : path_(std::move(path)), options_(std::move(options)) {}

Dataset CsvSource::load() const {
    std::ifstream in(path_);
    if (!in) throw CgrError("CsvSource: cannot open " + path_.string());

    std::string line;
    if (!std::getline(in, line)) throw CgrError("CsvSource: empty file " + path_.string());
    auto header = split_csv_line(line, options_.delimiter);
    for (auto& h : header) h = trim(h);

    std::ptrdiff_t time_idx = -1;
    if (!options_.time_column.empty()) {
        for (std::size_t i = 0; i < header.size(); ++i)
            if (header[i] == options_.time_column) time_idx = static_cast<std::ptrdiff_t>(i);
        if (time_idx < 0) throw CgrError("CsvSource: time column '" + options_.time_column + "' not found");
    }

    Dataset ds;
    std::size_t row = 0;
    while (std::getline(in, line)) {
        if (trim(line).empty()) continue;
        auto cells = split_csv_line(line, options_.delimiter);
        Record r;
        bool time_ok = true;
        for (std::size_t i = 0; i < header.size() && i < cells.size(); ++i) {
            std::string cell = trim(cells[i]);
            if (static_cast<std::ptrdiff_t>(i) == time_idx) {
                if (auto t = to_number(cell)) r.time = *t;
                else if (auto t2 = parse_iso_time(cell)) r.time = *t2;
                else time_ok = false;
                r.text[header[i]] = cell; // keep original text too
                continue;
            }
            if (cell.empty()) continue; // missing value: field simply absent
            if (auto v = to_number(cell)) r.numeric[header[i]] = *v;
            else r.text[header[i]] = cell;
        }
        if (time_idx < 0) r.time = static_cast<double>(row);
        ++row;
        if (!time_ok) {
            if (options_.skip_rows_with_missing_time) continue;
            throw CgrError("CsvSource: cannot parse time on data row " + std::to_string(row));
        }
        ds.records.push_back(std::move(r));
    }
    if (options_.sort_by_time) ds.sort_by_time();
    return ds;
}

} // namespace cgr
