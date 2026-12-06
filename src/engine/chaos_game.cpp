#include "cgr/engine/chaos_game.hpp"

namespace cgr {

SequenceDriver::SequenceDriver(const SymbolSequence& sequence) : seq_(&sequence) { sequence.validate(); }

std::optional<std::size_t> SequenceDriver::next(Rng& /*rng*/) {
    if (pos_ >= seq_->symbols.size()) return std::nullopt;
    return static_cast<std::size_t>(seq_->symbols[pos_++] - 1);
}

RandomDriver::RandomDriver(std::size_t maps, std::size_t steps, std::vector<double> weights) : steps_(steps) {
    if (maps == 0) throw CgrError("RandomDriver: no maps");
    if (weights.empty()) weights.assign(maps, 1.0);
    if (weights.size() != maps) throw CgrError("RandomDriver: weights size must equal number of maps");
    dist_ = std::discrete_distribution<std::size_t>(weights.begin(), weights.end());
}

std::optional<std::size_t> RandomDriver::next(Rng& rng) {
    if (done_ >= steps_) return std::nullopt;
    ++done_;
    return dist_(rng);
}

void ChaosGame::stream(const IteratedFunctionSystem& ifs, Driver& driver, Rng& rng,
                       const std::function<void(std::span<const double>)>& visit) const {
    std::vector<double> p = ifs.start_point();
    if (p.size() != ifs.dimension()) throw CgrError("ChaosGame: start point has wrong dimension");
    std::size_t step = 0;
    while (auto idx = driver.next(rng)) {
        if (*idx >= ifs.size()) throw CgrError("ChaosGame: driver chose a map the IFS does not have");
        ifs.apply(*idx, p);
        if (++step > options_.skip) visit(p);
    }
}

PointCloud ChaosGame::run(const IteratedFunctionSystem& ifs, Driver& driver, Rng& rng) const {
    PointCloud cloud;
    cloud.dim = ifs.dimension();
    stream(ifs, driver, rng, [&](std::span<const double> p) { cloud.coords.insert(cloud.coords.end(), p.begin(), p.end()); });
    return cloud;
}

PointCloud ChaosGame::play(const GridIFS& ifs, const SymbolSequence& seq) const {
    if (seq.alphabet > ifs.size())
        throw CgrError("ChaosGame::play: sequence alphabet is larger than the number of bins");
    SequenceDriver driver(seq);
    Rng unused(0);
    PointCloud cloud;
    cloud.dim = ifs.dimension();
    cloud.coords.reserve(seq.size() * cloud.dim);
    stream(ifs, driver, unused, [&](std::span<const double> p) { cloud.coords.insert(cloud.coords.end(), p.begin(), p.end()); });
    return cloud;
}

} // namespace cgr
