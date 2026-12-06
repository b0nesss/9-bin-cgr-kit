#pragma once
// Pipeline: runs a complete analysis described by a Config, writing all results to a folder.
// Every step uses the polymorphic components above, chosen by name through the Registry.
//
// Sections (all optional except [data], [grid] and [encoding]):
//   [data]       file, time, delimiter, min.<field>, max.<field>
//   [grid]       k, d
//   [encoding]   attributes = a, b, ...      (each described in [attribute.<name>])
//   [attribute.X] type = numeric|category, field, binner, levels, edges, min, max, categories, fallback
//   [segment]    type = none|event|count|time  (+ field, threshold, merge_days | size | width_days)
//   [analysis]   orders = 2,3   top = 10   min_expected = 5   points = true
//   [compare]    measure = proximity_index   order = 3   reference = last|first|<label>
//   [surrogate]  types = shuffle, markov1   runs = 100   order = 2   seed = 42
//   [output]     dir = results   exporters = csv, bmp   image_size = 512

#include "cgr/app/config.hpp"
#include "cgr/segment/segmenter.hpp"

#include <filesystem>
#include <ostream>
#include <string>
#include <vector>

namespace cgr {

struct PipelineResult {
    std::filesystem::path output_dir;
    std::size_t records = 0;
    std::size_t alphabet = 0;
    std::vector<Segment> segments;
    std::vector<std::filesystem::path> files;   ///< everything written
    std::string summary;                        ///< human-readable text (also in summary.txt)
};

class Pipeline {
public:
    explicit Pipeline(Config config) : config_(std::move(config)) {}
    PipelineResult run(std::ostream* log = nullptr) const;

private:
    Config config_;
};

} // namespace cgr
