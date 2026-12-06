#pragma once
// Factories map names used in config files to concrete classes.
// To plug in your own component, register it once at start-up:
//
//   cgr::Registry::instance().binners.add("my_binner",
//       [](const cgr::ConfigSection& s) { return std::make_unique<MyBinner>(s.get_size("levels")); });

#include "cgr/app/config.hpp"
#include "cgr/compare/similarity.hpp"
#include "cgr/encoding/encoder.hpp"
#include "cgr/io/exporter.hpp"
#include "cgr/segment/segmenter.hpp"
#include "cgr/surrogate/surrogate.hpp"

#include <concepts>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace cgr {

/// Generic named factory. `Context...` are extra arguments a creator needs (e.g. a reference sequence).
template <typename Base, typename... Context>
class Factory {
public:
    using Creator = std::function<std::unique_ptr<Base>(const ConfigSection&, const Context&...)>;

    void add(const std::string& name, Creator creator) { creators_[name] = std::move(creator); }

    [[nodiscard]] bool contains(const std::string& name) const { return creators_.contains(name); }

    [[nodiscard]] std::unique_ptr<Base> create(const std::string& name, const ConfigSection& section,
                                               const Context&... context) const {
        auto it = creators_.find(name);
        if (it == creators_.end()) {
            std::string known;
            for (const auto& [k, v] : creators_) known += (known.empty() ? "" : ", ") + k;
            throw CgrError("unknown component '" + name + "'. Known: " + known);
        }
        return it->second(section, context...);
    }

    [[nodiscard]] std::vector<std::string> names() const {
        std::vector<std::string> out;
        for (const auto& [k, v] : creators_) out.push_back(k);
        return out;
    }

private:
    std::map<std::string, Creator> creators_;
};

struct Registry {
    Factory<Binner> binners;
    Factory<AttributeCoder> attributes;                       ///< "numeric", "category"
    Factory<Segmenter> segmenters;
    Factory<SimilarityMeasure> measures;
    Factory<Exporter> exporters;
    Factory<SurrogateGenerator, SymbolSequence> surrogates;   ///< creators get the reference sequence

    /// The global registry with all built-in components already registered.
    static Registry& instance();
};

} // namespace cgr
