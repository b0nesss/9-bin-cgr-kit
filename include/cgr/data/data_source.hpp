#pragma once
// DataSource: polymorphic loader. Add new sources (database, API, other file formats)
// by deriving from DataSource; the rest of the toolkit only sees a Dataset.

#include "cgr/data/dataset.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace cgr {

class DataSource {
public:
    virtual ~DataSource() = default;
    [[nodiscard]] virtual Dataset load() const = 0;
    [[nodiscard]] virtual std::string name() const = 0;
};

struct CsvOptions {
    char delimiter = ',';
    std::string time_column = "time";   ///< numeric or ISO-8601 date/time; empty = use row order
    bool sort_by_time = true;
    bool skip_rows_with_missing_time = true;
};

/// Reads a CSV with a header row. Cells that parse as numbers become numeric fields,
/// everything else becomes text fields. Handles quoted cells ("a, b").
class CsvSource final : public DataSource {
public:
    explicit CsvSource(std::filesystem::path path, CsvOptions options = {});
    [[nodiscard]] Dataset load() const override;
    [[nodiscard]] std::string name() const override { return "csv:" + path_.string(); }

private:
    std::filesystem::path path_;
    CsvOptions options_;
};

/// Wraps an already-built Dataset (useful for tests and programmatic use).
class InMemorySource final : public DataSource {
public:
    explicit InMemorySource(Dataset data) : data_(std::move(data)) {}
    [[nodiscard]] Dataset load() const override { return data_; }
    [[nodiscard]] std::string name() const override { return "memory"; }

private:
    Dataset data_;
};

/// Split one CSV line into cells (supports double-quoted cells).
std::vector<std::string> split_csv_line(const std::string& line, char delimiter);

} // namespace cgr
