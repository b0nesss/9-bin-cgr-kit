#pragma once
// Segmenters split a time-ordered dataset into periods, e.g. "between large earthquakes"
// as in the Epicentre paper's subseries. Each segment is a [begin, end) range of records,
// which also indexes the symbol sequence built from the same dataset.

#include "cgr/data/dataset.hpp"

#include <string>
#include <vector>

namespace cgr {

struct Segment {
    std::size_t begin = 0;   ///< first record (inclusive)
    std::size_t end = 0;     ///< one past the last record
    std::string label;
    [[nodiscard]] std::size_t size() const noexcept { return end - begin; }
};

class Segmenter {
public:
    virtual ~Segmenter() = default;
    [[nodiscard]] virtual std::vector<Segment> segment(const Dataset& data) const = 0;
    [[nodiscard]] virtual std::string name() const = 0;
};

/// Whole dataset as one segment.
class NoSegmenter final : public Segmenter {
public:
    [[nodiscard]] std::vector<Segment> segment(const Dataset& data) const override;
    [[nodiscard]] std::string name() const override { return "none"; }
};

/// Close a segment after every record whose `field` exceeds `threshold` (the event is the
/// last record of its segment, like "SSQ ends with the M>7 earthquake").
/// If the next qualifying event comes within `merge_window` (same time units as Record::time),
/// the two segments are merged, mirroring how aftershocks were merged in the paper.
/// With `same_field` set (e.g. "zone"), events are merged only if that text field is equal,
/// i.e. "an aftershock is a later big event in the SAME zone within the window".
class EventSegmenter final : public Segmenter {
public:
    EventSegmenter(std::string field, double threshold, double merge_window = 0.0, std::string same_field = "");
    [[nodiscard]] std::vector<Segment> segment(const Dataset& data) const override;
    [[nodiscard]] std::string name() const override;

private:
    std::string field_;
    double threshold_, merge_window_;
    std::string same_field_;
};

/// Explicit cut times: segment i ends with the last record whose time is <= cuts[i].
/// For reproducing a published split exactly, or when the breakpoints are known in advance.
class CutSegmenter final : public Segmenter {
public:
    explicit CutSegmenter(std::vector<double> cuts);
    [[nodiscard]] std::vector<Segment> segment(const Dataset& data) const override;
    [[nodiscard]] std::string name() const override;

private:
    std::vector<double> cuts_;
};

/// Fixed number of records per segment (last one may be shorter).
class CountSegmenter final : public Segmenter {
public:
    explicit CountSegmenter(std::size_t per_segment);
    [[nodiscard]] std::vector<Segment> segment(const Dataset& data) const override;
    [[nodiscard]] std::string name() const override;

private:
    std::size_t n_;
};

/// Consecutive windows of fixed duration (in Record::time units).
class TimeWindowSegmenter final : public Segmenter {
public:
    explicit TimeWindowSegmenter(double width);
    [[nodiscard]] std::vector<Segment> segment(const Dataset& data) const override;
    [[nodiscard]] std::string name() const override;

private:
    double width_;
};

} // namespace cgr
