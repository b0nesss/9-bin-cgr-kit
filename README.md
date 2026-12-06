# cgrkit: Multi-Bin Driven IFS / Chaos Game Representation Toolkit (C++20)

A general-purpose toolkit for analysing ordered data with a **multi-bin driven Iterated Function
System** (Chaos Game Representation, CGR). It generalises the 4-bin method of Shaju & Kamal (2023)
and Shaju, Kamal & Panwar (2023) to a `k x k` grid on the unit square. The main case is the **nine-bin square (k = 3)**; k = 2
reproduces the published 4-bin method, so results can be checked against the papers.

| Grid | k | Bins | Map |
|---|---|---|---|
| Papers' square | 2 | 4 | `T(P) = (P + c)/2`, "halfway to a corner" |
| **Nine-bin square** | **3** | **9** | `T(P) = (P + c)/3`, e.g. `T8(x,y) = (x/3, y/3) + (1/3, 2/3)` |
| general | k | k² | `T_c(P) = (P + c)/k`, with `c = (col, row)/k` |

The k² copies tile the unit square exactly (`k² x (1/k)² = 1`), so random data fills it
evenly and every pattern in a picture comes from the data. The whole toolkit is C++ only.

No external dependencies. Only a C++20 compiler and CMake are needed.

---

## 1. Build

Requirements: **CMake 3.20+** and a C++20 compiler with `<format>`
(GCC 13+, Clang 17+, or Visual Studio 2022 17.6+).

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build            # or: ./build/cgr_tests
./build/cgr_verify results/nine_bin_depth_mag   # independent check (after a cgr_run, see section 8)
```

On Windows with Visual Studio, use `cmake --build build --config Release`; the programs end up in `build/Release/`.

## 2. Quick start

```bash
cd build
./make_synthetic_quakes ../data/synthetic_quakes.csv     # FAKE catalogue for trying things out
./cgr_demo                                               # walkthrough + pictures in ./demo_output
./cgr_run ../configs/nine_bin_depth_mag.ini              # full analysis -> ../results/...
./cgr_run --list                                         # component names usable in configs
```

> `make_synthetic_quakes` produces **synthetic** data (a simple clustering model). It is only for
> testing the software. Use a real catalogue (e.g. a USGS CSV export) for any scientific result.

Three example configurations are included:

| Config | Grid | What it shows |
|---|---|---|
| `configs/paper_4bin_zones.ini` | k=2 | The Epicentre paper's structure: 4 zones, subseries split at M > 7 (merged within 100 days), Proximity Index vs the latest period, surrogate tests |
| `configs/nine_bin_depth_mag.ini` | k=3 | 9 bins: x-axis = depth (3 levels), y-axis = magnitude (3 levels) |

## 3. How it is organised

Each folder under `include/cgr/` and `src/` is one part of the job:

| Folder | Plain-words job | Main types |
|---|---|---|
| `core/` | Shared basics | `Symbol`, `SymbolSequence`, `PointCloud`, `GridSpec(k)` |
| `data/` | **Read data** and put it in time order | `Dataset`, `Record`, `DataSource` → `CsvSource`, `InMemorySource` |
| `encoding/` | **Turn values into symbols** (binning / coarse-graining) | `Binner` → `EqualWidthBinner`, `QuantileBinner`, `ThresholdBinner`; `AttributeCoder` → `NumericAttribute`, `CategoryAttribute`; `Encoder` → `ProductEncoder`, `FunctionEncoder` |
| `ifs/` | **The rulebook**: the maps | `IteratedFunctionSystem` → `GridIFS`, `AffineIFS` |
| `engine/` | **The player**: plays the chaos game | `Driver` → `SequenceDriver`, `RandomDriver`; `ChaosGame` |
| `analysis/` | **Count patterns**, name boxes, statistics | `AddressCodec`, `PatternArray`, `PatternReport` |
| `compare/` | **Compare two results** | `SimilarityMeasure` → `ProximityIndex`, `EuclideanDistance`, `HellingerDistance` |
| `surrogate/` | **Fake sequences** and significance tests | `SurrogateGenerator` → `UniformSurrogate`, `PeriodicSurrogate`, `WeightedSurrogate`, `ShuffleSurrogate`, `MarkovSurrogate`; `surrogate_test()` |
| `segment/` | **Split into periods** | `Segmenter` → `NoSegmenter`, `EventSegmenter`, `CountSegmenter`, `TimeWindowSegmenter` |
| `io/` | **Save results** | `Exporter` → `CsvExporter`, `BmpExporter`; point/report/matrix writers |
| `app/` | **Connect everything** from a config file | `Config`, `Registry` (factories), `Pipeline` |

```
 CSV ─► data ─► encoding ─► symbols ─┬─► analysis ─► PC arrays, addresses, reports ─► compare (PI)
                                     └─► engine + ifs ─► points ─► io (pictures, files)
 surrogate: fake symbol sequences through the same path      segment: cut into periods first
```

### Design decisions

* **Polymorphism where applications plug in.** Every replaceable part is an abstract base class
  (`Binner`, `Encoder`, `IteratedFunctionSystem`, `Driver`, `SimilarityMeasure`,
  `SurrogateGenerator`, `Segmenter`, `Exporter`, `DataSource`). Concrete classes are created by
  name through the `Registry`, so config files choose components without recompiling.
* **Templates where performance matters.** `Factory<Base, Context...>` is generic, and the hot
  loops (pattern counting) are non-virtual.
* **Analysis works on symbols, geometry is for pictures.** A box address is the last M symbols
  read backwards, so `PatternArray::from_symbols` counts patterns exactly with integer arithmetic.
  The chaos-game points are only needed for drawing. A test checks that both give identical counts.
* **Generic in k and d.** Nothing assumes 4 or 8 bins.

## 4. Using it as a library

```cpp
#include "cgr/cgr.hpp"
using namespace cgr;

Dataset data = CsvSource("catalogue.csv").load();               // sorted by "time"

ProductEncoder enc;                                              // 9 bins: depth x magnitude
enc.add(std::make_unique<NumericAttribute>("depth", std::make_unique<ThresholdBinner>(std::vector<double>{20, 50})));
enc.add(std::make_unique<NumericAttribute>("mag",   std::make_unique<ThresholdBinner>(std::vector<double>{4.5, 5.5})));
enc.fit(data);
SymbolSequence seq = enc.encode_all(data);

GridSpec grid(3, 2);
PatternArray pc = PatternArray::from_symbols(seq, grid, 3);     // order-3 PC array
PatternReport report(pc, seq.frequencies());
for (const auto& s : report.most_frequent(5)) std::cout << s.address << " " << s.percent << "%\n";

BmpExporter().write(pc, "pc_order3");                            // picture
double pi = ProximityIndex().compare(pc, other_pc);              // compare with another period
```

Link against the `cgr` target (`target_link_libraries(myapp PRIVATE cgr::cgr)` after `add_subdirectory(cgrkit)`).

## 5. Extending (for later applications)

Derive from the interface and register a creator once. See `examples/custom_components.cpp`.

```cpp
class LogBinner final : public cgr::Binner { /* levels(), assign(), name(), edges(), clone() */ };

cgr::Registry::instance().binners.add("log", [](const cgr::ConfigSection& s) {
    return std::make_unique<LogBinner>(s.get_size("levels"), s.get_double("min"), s.get_double("max"));
});
// now usable in configs:  binner = log
```

The same pattern works for segmenters, measures, exporters and surrogates. For one-off rules
(e.g. "which tectonic zone contains this latitude/longitude?") use `FunctionEncoder` with a lambda.

## 6. Configuration reference

```ini
[data]
file = path/to/catalogue.csv      ; relative to the config file
time = time                       ; numeric or ISO-8601 (2015-05-12T07:05:19Z)
delimiter = ,                     ; or "tab"
min.mag = 3.5                     ; optional filters: min.<field> / max.<field>

[grid]
k = 3                             ; divisions per axis

[encoding]
attributes = depth, mag           ; each described in [attribute.<name>]; combined by mixed radix

[attribute.depth]
type = numeric                    ; numeric | category
field = depth                     ; defaults to the name after "attribute."
binner = thresholds               ; thresholds | equal_width | quantile | (your own)
edges = 20, 50                    ; thresholds: inclusive upper edges -> levels = edges + 1
; levels = 3   min = 0   max = 700   (equal_width / quantile)

[attribute.zone]
type = category
categories = CIR, NH, NEH, BA     ; label order
; fallback = BA                   ; category for unknown values (otherwise an error)

[segment]
type = event                      ; none | event | count | time
field = mag
threshold = 7.0                   ; a segment ends with each event above this
merge_days = 100                  ; merge events closer than this (aftershocks)
; size = 1000 (count)   width_days = 365 (time)

[analysis]
orders = 2, 3
top = 10
min_expected = 5                  ; empty boxes reported as "forbidden" only if expected >= this
points = true                     ; write chaos-game points

[compare]                         ; used when there is more than one segment
measure = proximity_index         ; proximity_index | euclidean | hellinger
order = 3
reference = last                  ; last | first | <segment label>

[surrogate]
types = shuffle, markov1          ; uniform | weighted | shuffle | markov1 | periodic
runs = 100
order = 3                         ; markov1 is only informative at order >= 3
seed = 42

[output]
dir = results
exporters = csv, bmp
image_size = 512
```

**Attribute-to-axis rule:** with 2 attributes of exactly `k` levels each, the first is the x-axis
(column) and the second the y-axis (row), so picture regions have physical meaning. A single
attribute with up to k² levels (e.g. 9 categories) is also fine: its levels are simply labels 1..9.
Otherwise symbols are numbered by mixed radix and the summary prints a note.

If the encoding has fewer symbols than `k²` bins, the unused bins simply stay empty. Expected
frequencies are always computed from the observed symbol frequencies, so this is handled correctly.

## 7. Output files (`[output] dir`)

| File | Contents |
|---|---|
| `summary.txt` | Everything below in readable form: frequencies, top/bottom/forbidden patterns, PI, surrogate tests |
| `sequence.csv` | time, symbol for every record |
| `arrays/<segment>_order<M>.csv/.bmp` | PC array per segment and order (BMP: the square, row 1 at the bottom) |
| `reports/<segment>_order<M>_patterns.csv` | Every box: address, pattern (oldest first), count, %, expected %, observed/expected, P(empty by chance) |
| `points.csv/.bmp` | Chaos-game points of the full sequence |
| `compare/<measure>_order<M>.csv` | Distance matrix between segments |
| `surrogate/<type>_order<M>.csv` | Per box: observed, surrogate mean/sd, z, empirical p-values |

**Reading addresses:** an address is the pattern **read backwards** (newest event first), as in the
papers' tables. The `pattern` column gives the same thing in the order events happened.

## 8. What the tests verify

`ctest` runs 27 test cases, including:

* the papers' Fig. 2 example `412113424` visits boxes 214, 121, 112, 311, 431, 243, 424;
* the nine-bin maps match `T(x,y) = (x/3, y/3) + offset`, and the length-2 address layout matches the slide;
* counting from symbols equals counting chaos-game points, for 4- and 9-bin grids;
* uniform random data fills every grid evenly; a periodic sequence occupies only a few boxes;
* Proximity Index: 0 for identical arrays, symmetric, equals half the L1 distance, 100 for disjoint
  arrays, and never decreases with order;
* binners, encoders, segmenters (including aftershock merging), CSV parsing, exporters, config and registry.

### Independent check: `cgr_verify`

The tests above were written together with the library, so `verify/independent_check.cpp` is a
second opinion that **shares no code with it**. It rebuilds everything from the definitions with
exact integer arithmetic and checks:

* both papers' worked examples (`412113424` -> 214 ... 424; `132144231` -> 31 ... 13);
* every point in `points.csv` follows the nine-bin rules T1..T9;
* every order-2 and order-3 box count in `reports/` equals the box read off the exact geometry,
  and equals the last M symbols read backwards.

It also reports how many points a naive double-precision chaos game would put in the wrong box.
After a long run of one symbol (e.g. 3,3,3,...) a `double` coordinate rounds to exactly 1.0 and the
next few boxes are misread (22 of 14,503 order-3 points on the sample data). cgrkit counts patterns
from the symbols, so its counts are exact; the points are used only for pictures.

## 9. Still to do / to check with your supervisor

* Run the 4-bin configuration on the **real catalogue** and compare with the published tables and
  the supervisor's MATLAB code (`github.com/cyrilcs1/CGR-EPICENTRE`, `CGR-EQ-Focal-Depth-Analyzer`).
* Decide the real-data application(s) and the binning choices.
