#include "cgr/segment/segmenter.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace cgr {

std::vector<Segment> NoSegmenter::segment(const Dataset& data) const {
    return {Segment{0, data.size(), "all"}};
}

EventSegmenter::EventSegmenter(std::string field, double threshold, double merge_window, std::string same_field)
    : field_(std::move(field)), threshold_(threshold), merge_window_(merge_window), same_field_(std::move(same_field)) {}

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
            data.records[events[j + 1]].time - data.records[events[j]].time <= merge_window_) {
            if (same_field_.empty()) continue;
            const auto& a = data.records[events[j]].text;
            const auto& b = data.records[events[j + 1]].text;
            auto ia = a.find(same_field_), ib = b.find(same_field_);
            if (ia != a.end() && ib != b.end() && ia->second == ib->second) continue;
        }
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
    std::string merge = merge_window_ > 0 ? std::format(", merge within {:g} days", merge_window_ / 86400.0) : "";
    if (!merge.empty() && !same_field_.empty()) merge += " if same " + same_field_;
    return std::format("event({} > {}{})", field_, threshold_, merge);
}

CutSegmenter::CutSegmenter(std::vector<double> cuts) : cuts_(std::move(cuts)) {
    if (!std::is_sorted(cuts_.begin(), cuts_.end())) throw CgrError("CutSegmenter: cut times must be in increasing order");
}

std::vector<Segment> CutSegmenter::segment(const Dataset& data) const {
    std::vector<Segment> out;
    std::size_t begin = 0, i = 0;
    for (double cut : cuts_) {
        while (i < data.size() && data.records[i].time <= cut) ++i;
        if (i > begin) {
            out.push_back({begin, i, std::format("S{}", out.size() + 1)});
            begin = i;
        }
    }
    if (begin < data.size()) out.push_back({begin, data.size(), std::format("S{}", out.size() + 1)});
    return out;
}

std::string CutSegmenter::name() const { return std::format("cuts({} cut times)", cuts_.size()); }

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
