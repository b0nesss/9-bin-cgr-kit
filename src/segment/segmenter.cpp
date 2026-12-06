#include "cgr/segment/segmenter.hpp"

#include <cmath>
#include <format>

namespace cgr {

std::vector<Segment> NoSegmenter::segment(const Dataset& data) const {
    return {Segment{0, data.size(), "all"}};
}

EventSegmenter::EventSegmenter(std::string field, double threshold, double merge_window)
    : field_(std::move(field)), threshold_(threshold), merge_window_(merge_window) {}

std::vector<Segment> EventSegmenter::segment(const Dataset& data) const {
    // Indices of qualifying events.
    std::vector<std::size_t> events;
    for (std::size_t i = 0; i < data.size(); ++i) {
        auto v = data.records[i].try_number(field_);
        if (v && *v > threshold_) events.push_back(i);
    }
    // Merge: drop an event boundary if the next event follows within the merge window.
    std::vector<std::size_t> cuts;
    for (std::size_t j = 0; j < events.size(); ++j) {
        if (j + 1 < events.size() && merge_window_ > 0 &&
            data.records[events[j + 1]].time - data.records[events[j]].time <= merge_window_)
            continue;
        cuts.push_back(events[j]);
    }
    std::vector<Segment> out;
    std::size_t begin = 0;
    for (std::size_t c : cuts) {
        out.push_back({begin, c + 1, std::format("S{}", out.size() + 1)});
        begin = c + 1;
    }
    if (begin < data.size()) out.push_back({begin, data.size(), std::format("S{}", out.size() + 1)});
    return out;
}

std::string EventSegmenter::name() const {
    return std::format("event({} > {}, merge={})", field_, threshold_, merge_window_);
}

CountSegmenter::CountSegmenter(std::size_t per_segment) : n_(per_segment) {
    if (!n_) throw CgrError("CountSegmenter: size must be > 0");
}

std::vector<Segment> CountSegmenter::segment(const Dataset& data) const {
    std::vector<Segment> out;
    for (std::size_t b = 0; b < data.size(); b += n_)
        out.push_back({b, std::min(b + n_, data.size()), std::format("S{}", out.size() + 1)});
    return out;
}

std::string CountSegmenter::name() const { return std::format("count({})", n_); }

TimeWindowSegmenter::TimeWindowSegmenter(double width) : width_(width) {
    if (!(width > 0)) throw CgrError("TimeWindowSegmenter: width must be > 0");
}

std::vector<Segment> TimeWindowSegmenter::segment(const Dataset& data) const {
    std::vector<Segment> out;
    if (data.empty()) return out;
    const double t0 = data.records.front().time;
    std::size_t begin = 0;
    long long current = 0;
    for (std::size_t i = 0; i < data.size(); ++i) {
        auto w = static_cast<long long>(std::floor((data.records[i].time - t0) / width_));
        if (w != current) {
            if (i > begin) out.push_back({begin, i, std::format("W{}", current + 1)});
            begin = i;
            current = w;
        }
    }
    out.push_back({begin, data.size(), std::format("W{}", current + 1)});
    return out;
}

std::string TimeWindowSegmenter::name() const { return std::format("time_window({})", width_); }

} // namespace cgr
