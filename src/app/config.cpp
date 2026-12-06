#include "cgr/app/config.hpp"

#include <cctype>
#include <fstream>
#include <sstream>

namespace cgr {

std::string trim_copy(const std::string& s) {
    auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return {};
    auto e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

std::string ConfigSection::get(const std::string& key) const {
    auto it = values_.find(key);
    if (it == values_.end()) throw CgrError("config [" + name_ + "]: missing key '" + key + "'");
    return it->second;
}

std::string ConfigSection::get(const std::string& key, const std::string& fallback) const {
    auto it = values_.find(key);
    return it == values_.end() ? fallback : it->second;
}

double ConfigSection::get_double(const std::string& key) const {
    const auto v = get(key);
    try { return std::stod(v); }
    catch (...) { throw CgrError("config [" + name_ + "]: '" + key + "' is not a number: " + v); }
}

double ConfigSection::get_double(const std::string& key, double fallback) const {
    return has(key) ? get_double(key) : fallback;
}

std::size_t ConfigSection::get_size(const std::string& key) const {
    const auto v = get(key);
    try {
        long long n = std::stoll(v);
        if (n < 0) throw CgrError("negative");
        return static_cast<std::size_t>(n);
    } catch (...) { throw CgrError("config [" + name_ + "]: '" + key + "' is not a non-negative integer: " + v); }
}

std::size_t ConfigSection::get_size(const std::string& key, std::size_t fallback) const {
    return has(key) ? get_size(key) : fallback;
}

bool ConfigSection::get_bool(const std::string& key, bool fallback) const {
    if (!has(key)) return fallback;
    auto v = get(key);
    for (auto& c : v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (v == "true" || v == "yes" || v == "1" || v == "on") return true;
    if (v == "false" || v == "no" || v == "0" || v == "off") return false;
    throw CgrError("config [" + name_ + "]: '" + key + "' is not a boolean: " + v);
}

std::vector<std::string> ConfigSection::get_list(const std::string& key) const {
    std::vector<std::string> out;
    if (!has(key)) return out;
    std::stringstream ss(get(key));
    std::string item;
    while (std::getline(ss, item, ',')) {
        item = trim_copy(item);
        if (!item.empty()) out.push_back(item);
    }
    return out;
}

std::vector<double> ConfigSection::get_doubles(const std::string& key) const {
    std::vector<double> out;
    for (const auto& s : get_list(key)) {
        try { out.push_back(std::stod(s)); }
        catch (...) { throw CgrError("config [" + name_ + "]: '" + key + "' has a non-number: " + s); }
    }
    return out;
}

std::vector<std::size_t> ConfigSection::get_sizes(const std::string& key) const {
    std::vector<std::size_t> out;
    for (double v : get_doubles(key)) {
        if (v < 0 || v != static_cast<double>(static_cast<std::size_t>(v)))
            throw CgrError("config [" + name_ + "]: '" + key + "' must be non-negative integers");
        out.push_back(static_cast<std::size_t>(v));
    }
    return out;
}

Config Config::parse(const std::string& text) {
    Config cfg;
    std::stringstream in(text);
    std::string line, current, last_key;
    std::size_t lineno = 0;
    while (std::getline(in, line)) {
        ++lineno;
        const bool indented = !line.empty() && (line.front() == ' ' || line.front() == '\t');
        // strip comments (; or #) that are not inside the value's quotes (quotes unsupported: keep simple)
        auto c = line.find_first_of(";#");
        if (c != std::string::npos) line = line.substr(0, c);
        line = trim_copy(line);
        if (line.empty()) continue;
        if (line.front() == '[') {
            if (line.back() != ']') throw CgrError("config line " + std::to_string(lineno) + ": bad section header");
            current = trim_copy(line.substr(1, line.size() - 2));
            last_key.clear();
            cfg.sections_.try_emplace(current, current);
            continue;
        }
        auto eq = line.find('=');
        if (eq == std::string::npos && indented && !last_key.empty()) {   // continuation of a long value
            auto& sec = cfg.sections_.at(current);
            sec.set(last_key, sec.get(last_key) + " " + line);
            continue;
        }
        if (eq == std::string::npos) throw CgrError("config line " + std::to_string(lineno) + ": expected key = value");
        if (current.empty()) throw CgrError("config line " + std::to_string(lineno) + ": key outside a [section]");
        last_key = trim_copy(line.substr(0, eq));
        cfg.sections_.at(current).set(last_key, trim_copy(line.substr(eq + 1)));
    }
    return cfg;
}

Config Config::load(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in) throw CgrError("cannot open config file " + path.string());
    std::stringstream ss;
    ss << in.rdbuf();
    Config cfg = parse(ss.str());
    cfg.base_dir_ = path.has_parent_path() ? path.parent_path() : std::filesystem::path(".");
    return cfg;
}

const ConfigSection& Config::section(const std::string& name) const {
    auto it = sections_.find(name);
    if (it == sections_.end()) throw CgrError("config: missing section [" + name + "]");
    return it->second;
}

const ConfigSection& Config::section_or_empty(const std::string& name) const {
    auto it = sections_.find(name);
    return it == sections_.end() ? empty_ : it->second;
}

ConfigSection& Config::edit(const std::string& name) {
    return sections_.try_emplace(name, name).first->second;
}

std::vector<std::string> Config::section_names() const {
    std::vector<std::string> out;
    for (const auto& [k, v] : sections_) out.push_back(k);
    return out;
}

} // namespace cgr
