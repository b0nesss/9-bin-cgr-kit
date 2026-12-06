#pragma once
// Tiny INI-style configuration reader so applications can choose components by name
// without recompiling.
//
//   [section]
//   key = value        ; comment
//   list = a, b, c     # comment

#include "cgr/core/types.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace cgr {

class ConfigSection {
public:
    ConfigSection() = default;
    explicit ConfigSection(std::string name) : name_(std::move(name)) {}

    [[nodiscard]] const std::string& name() const noexcept { return name_; }
    [[nodiscard]] bool has(const std::string& key) const { return values_.contains(key); }
    void set(const std::string& key, std::string value) { values_[key] = std::move(value); }

    [[nodiscard]] std::string get(const std::string& key) const;                       ///< throws if missing
    [[nodiscard]] std::string get(const std::string& key, const std::string& fallback) const;
    [[nodiscard]] double get_double(const std::string& key) const;
    [[nodiscard]] double get_double(const std::string& key, double fallback) const;
    [[nodiscard]] std::size_t get_size(const std::string& key) const;
    [[nodiscard]] std::size_t get_size(const std::string& key, std::size_t fallback) const;
    [[nodiscard]] bool get_bool(const std::string& key, bool fallback) const;
    [[nodiscard]] std::vector<std::string> get_list(const std::string& key) const;     ///< comma separated
    [[nodiscard]] std::vector<double> get_doubles(const std::string& key) const;
    [[nodiscard]] std::vector<std::size_t> get_sizes(const std::string& key) const;
    [[nodiscard]] const std::map<std::string, std::string>& values() const noexcept { return values_; }

private:
    std::string name_;
    std::map<std::string, std::string> values_;
};

class Config {
public:
    static Config parse(const std::string& text);
    static Config load(const std::filesystem::path& path);

    [[nodiscard]] bool has(const std::string& section) const { return sections_.contains(section); }
    [[nodiscard]] const ConfigSection& section(const std::string& name) const;   ///< throws if missing
    /// Returns an empty section if missing (so defaults apply).
    [[nodiscard]] const ConfigSection& section_or_empty(const std::string& name) const;
    ConfigSection& edit(const std::string& name);
    [[nodiscard]] std::vector<std::string> section_names() const;
    [[nodiscard]] const std::filesystem::path& base_dir() const noexcept { return base_dir_; }

private:
    std::map<std::string, ConfigSection> sections_;
    std::filesystem::path base_dir_;
    static inline const ConfigSection empty_{};
};

std::string trim_copy(const std::string& s);

} // namespace cgr
