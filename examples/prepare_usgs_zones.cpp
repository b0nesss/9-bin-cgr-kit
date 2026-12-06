// prepare_usgs_zones: turn USGS catalogue CSV exports into the input of configs/paper_4bin_usgs.ini.
//
// It reproduces the data preparation of Shaju, Kamal & Panwar (2023), Chaos Solitons Fractals 173,
// 113680, Section 3: every epicentre is put into one of four zones along the Indian Plate boundary,
// and epicentres outside all four zones are dropped.
//
//   Zone 1 CIR  Central Indian Ridge + NW margin : 5S-25N, 56E-71E   and   25N-35.5N, 64.5E-72E
//   Zone 2 NH   Northern Himalayas                : 25N-36N, 72.5E-86E
//   Zone 3 NEH  North East Himalayas              : 15N-29N, 86E-100E   (see note on 15-15.2N)
//   Zone 4 BA   Burmese Arc / subduction          : 2N-15.2N, 89E-100E
//
// The paper's boxes for zones 3 and 4 overlap between 15N and 15.2N (east of 89E). The map in the
// paper (Fig. 3) draws the zone 3/4 border as one line, so events in that strip go to zone 4 here;
// the program reports how many events this decision affects.
//
// Usage: prepare_usgs_zones out.csv in1.csv [in2.csv ...]
// Output columns: time,latitude,longitude,depth,mag,magType,zone

#include "cgr/cgr.hpp"

#include <format>
#include <fstream>
#include <iostream>

namespace {

struct Box { double lat0, lat1, lon0, lon1; };
bool inside(const Box& b, double lat, double lon) {
    return lat >= b.lat0 && lat <= b.lat1 && lon >= b.lon0 && lon <= b.lon1;
}

// Checked in this order; the first match wins (so the 15-15.2N strip goes to BA).
const std::vector<std::pair<std::string, std::vector<Box>>> kZones = {
    {"CIR", {{-5, 25, 56, 71}, {25, 35.5, 64.5, 72}}},
    {"NH", {{25, 36, 72.5, 86}}},
    {"BA", {{2, 15.2, 89, 100}}},
    {"NEH", {{15, 29, 86, 100}}},
};

std::string csv_text(const std::string& s) {
    return s.find_first_of(",\"") == std::string::npos ? s : "\"" + s + "\"";
}

} // namespace

int main(int argc, char** argv) try {
    if (argc < 3) {
        std::cerr << "usage: prepare_usgs_zones out.csv in1.csv [in2.csv ...]\n";
        return 2;
    }
    cgr::Dataset all;
    for (int i = 2; i < argc; ++i) {
        auto part = cgr::CsvSource(argv[i]).load();
        std::cout << std::format("read {:>6} events from {}\n", part.size(), argv[i]);
        all.records.insert(all.records.end(), part.records.begin(), part.records.end());
    }
    all.sort_by_time();

    std::ofstream out(argv[1]);
    if (!out) throw cgr::CgrError(std::string("cannot write ") + argv[1]);
    out << "time,latitude,longitude,depth,mag,magType,zone\n";

    std::map<std::string, std::size_t> per_zone;
    std::size_t outside = 0, strip = 0, not_quake = 0, kept = 0;
    for (const auto& r : all.records) {
        // keep only earthquakes (USGS also lists explosions, quarry blasts, ...)
        if (auto it = r.text.find("type"); it != r.text.end() && it->second != "earthquake") { ++not_quake; continue; }
        const double lat = r.number("latitude"), lon = r.number("longitude");
        std::string zone;
        for (const auto& [name, boxes] : kZones) {
            for (const auto& b : boxes) if (inside(b, lat, lon)) { zone = name; break; }
            if (!zone.empty()) break;
        }
        if (zone.empty()) { ++outside; continue; }
        if (lat >= 15 && lat <= 15.2 && lon >= 89) ++strip;
        ++per_zone[zone];
        ++kept;
        const auto depth = r.try_number("depth");
        const auto mt = r.text.find("magType");
        out << r.label("time") << ',' << std::format("{},{}", lat, lon) << ','
            << (depth ? std::format("{}", *depth) : "") << ',' << std::format("{}", r.number("mag")) << ','
            << csv_text(mt == r.text.end() ? "" : mt->second) << ',' << zone << '\n';
    }
    std::cout << std::format("\nkept {} events in the four zones; dropped {} outside the zones and {} non-earthquakes\n",
                             kept, outside, not_quake);
    for (const char* z : {"CIR", "NH", "NEH", "BA"}) std::cout << std::format("  {:>4}: {:>6}\n", z, per_zone[z]);
    std::cout << std::format("  ({} events lie in the 15-15.2N strip claimed by both NEH and BA; assigned to BA)\n", strip);
    std::cout << "wrote " << argv[1] << '\n';
    return 0;
} catch (const std::exception& e) {
    std::cerr << "error: " << e.what() << '\n';
    return 1;
}
