// make_synthetic_quakes: writes a realistic-looking but SYNTHETIC earthquake catalogue (CSV)
// so the pipeline can be tried before real data is prepared. It is NOT real data.
//
// Model (simplified ETAS-style clustering):
//  * background events arrive at random times between 1975 and 2018 in four zones
//    (CIR, NH, NEH, BA) with BA the most active, as in the Epicentre paper;
//  * magnitudes follow Gutenberg-Richter (b = 1) above 3.5, plus ~20 large (M 7-9) mainshocks;
//  * every event can trigger aftershocks in the same zone, more for bigger events,
//    with an Omori-like decay in time; aftershocks can trigger their own.
//
// Usage: make_synthetic_quakes [output.csv] [seed]

#include "cgr/data/dataset.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

struct Quake { double t_days; int zone; double lat, lon, depth, mag; };

static std::string iso(double days_since_1975) {
    // 1975-01-01 = day 1826 since 1970
    long long secs = static_cast<long long>((days_since_1975 + 1826.0) * 86400.0);
    long long z = secs / 86400 + 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = static_cast<unsigned>(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long y = static_cast<long long>(yoe) + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned d = doy - (153 * mp + 2) / 5 + 1;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;
    y += m <= 2;
    long long s = secs % 86400;
    return std::format("{:04}-{:02}-{:02}T{:02}:{:02}:{:02}Z", y, m, d, s / 3600, (s / 60) % 60, s % 60);
}

int main(int argc, char** argv) {
    const std::string path = argc > 1 ? argv[1] : "synthetic_quakes.csv";
    std::mt19937_64 rng(argc > 2 ? std::stoull(argv[2]) : 7);
    std::uniform_real_distribution<double> U(0.0, 1.0);

    const char* zone_name[] = {"CIR", "NH", "NEH", "BA"};
    const double zone_rate[] = {0.17, 0.17, 0.17, 0.49};
    // lat/lon boxes and typical depth (mean, sd) per zone
    const double box[4][4] = {{-5, 25, 56, 71}, {25, 36, 72.5, 86}, {15, 29, 86, 100}, {2, 15.2, 89, 100}};
    const double depth_mu[] = {12, 18, 45, 40}, depth_sd[] = {8, 12, 30, 35};
    const double span_days = 44.0 * 365.25;

    auto gr_mag = [&](double mmin, double mmax) {   // Gutenberg-Richter, b = 1, truncated
        double m = mmin - std::log10(1.0 - U(rng) * (1.0 - std::pow(10.0, -(mmax - mmin))));
        return std::min(m, mmax);
    };
    auto make = [&](double t, int z, double mag, const Quake* parent) {
        Quake q{t, z, 0, 0, 0, mag};
        if (parent) {
            std::normal_distribution<double> jitter(0.0, 0.3);
            q.lat = parent->lat + jitter(rng);
            q.lon = parent->lon + jitter(rng);
            q.depth = std::max(1.0, parent->depth + std::normal_distribution<double>(0, 6)(rng));
        } else {
            q.lat = box[z][0] + U(rng) * (box[z][1] - box[z][0]);
            q.lon = box[z][2] + U(rng) * (box[z][3] - box[z][2]);
            q.depth = std::max(1.0, std::normal_distribution<double>(depth_mu[z], depth_sd[z])(rng));
        }
        return q;
    };

    std::vector<Quake> all;
    std::discrete_distribution<int> zone_pick(std::begin(zone_rate), std::end(zone_rate));
    const int background = 7000;
    for (int i = 0; i < background; ++i) {
        int z = zone_pick(rng);
        all.push_back(make(U(rng) * span_days, z, gr_mag(3.5, 9.1), nullptr));
    }
    // ~20 large mainshocks (M 7.0-9.0), roughly as many as the Epicentre paper found for 1975-2018
    for (int i = 0; i < 20; ++i) {
        int z = zone_pick(rng);
        all.push_back(make(U(rng) * span_days, z, 7.05 + 1.95 * std::pow(U(rng), 3.0), nullptr));
    }
    // aftershock cascades (breadth-first over the growing list)
    for (std::size_t i = 0; i < all.size() && all.size() < 60000; ++i) {
        const Quake parent = all[i];
        double expected = 0.6 * std::pow(10.0, 0.8 * (parent.mag - 3.5)) / 6.0;
        int n = std::poisson_distribution<int>(std::min(expected, 3000.0))(rng);
        for (int j = 0; j < n; ++j) {
            double dt = 0.05 * (std::pow(1.0 - U(rng), -1.0 / 0.15) - 1.0);   // Omori-like, heavy tail
            if (dt > 3650) continue;
            double t = parent.t_days + dt;
            if (t > span_days) continue;
            all.push_back(make(t, parent.zone, gr_mag(3.5, std::max(3.6, parent.mag - 0.3)), &parent));
        }
    }
    std::sort(all.begin(), all.end(), [](const Quake& a, const Quake& b) { return a.t_days < b.t_days; });

    const std::filesystem::path fpath(path);
    if (fpath.has_parent_path()) std::filesystem::create_directories(fpath.parent_path());
    std::ofstream out(fpath);
    if (!out) {
        std::cerr << "error: cannot write " << path << '\n';
        return 1;
    }
    out << "time,latitude,longitude,depth,mag,zone\n";
    std::size_t big = 0;
    for (const auto& q : all) {
        out << std::format("{},{:.3f},{:.3f},{:.1f},{:.1f},{}\n", iso(q.t_days), q.lat, q.lon, q.depth, q.mag, zone_name[q.zone]);
        big += q.mag > 7.0;
    }
    out.close();
    if (!out) {
        std::cerr << "error: failed while writing " << path << '\n';
        return 1;
    }
    std::cout << std::format("Wrote {} synthetic events ({} with M > 7) to {}\n", all.size(), big, path);
}
