# Nine bins vs four bins on real earthquake data (depth x magnitude)

**Question.** The 4-bin square limits a sequence to 4 classes. Does the nine-bin square reveal structure in
real data that the 4-bin square hides, when both are applied to exactly the same events?

## Design

* **Data:** the 19,656 USGS events (1975-2018, M >= 3.5) in the four zones of Shaju et al. (2023), the same
  catalogue used in `docs/reproduction_shaju2023.md`. Ordered by time.
* **Nine bins (k = 3):** x = focal depth, y = magnitude.

  | | <= 20 km (S) | 20-70 km (I) | > 70 km (D) |
  |---|---|---|---|
  | **M >= 5.0 (large)** | 7: 5.15 % | 8: 8.82 % | 9: 1.01 % |
  | **M 4.5-4.9 (mid)** | 4: 10.79 % | 5: 24.15 % | 6: 3.47 % |
  | **M <= 4.4 (small)** | 1: 14.21 % | 2: 27.52 % | 3: 4.88 % |

* **Four bins (k = 2):** the same grid merged to 2 x 2 (depth <= 20 / > 20 km, M <= 4.4 / >= 4.5). Every 4-bin
  box is a union of 9-bin boxes (symbol map 1:1, 2:2, 3:2, 4:3, 5:4, 6:4, 7:3, 8:4, 9:4), so any difference
  between the two analyses comes from resolution alone.
* **Why these edges:** 60 % of the events have one of four fixed depths that USGS assigns when depth is poorly
  constrained (10 km: 4,794; 33 km: 3,535; 30 km: 2,836; 35 km: 747). The edges at 20 and 70 km keep each of these
  clusters inside one bin. Magnitudes have one decimal, so the edges 4.4 and 4.9 give M <= 4.4 / 4.5-4.9 / >= 5.0.
* **Tests:** shuffle surrogates (200; same symbol frequencies, order destroyed) at orders 2 and 3, and markov1
  surrogates (200; same one-step transition statistics) at order 3. A box is flagged at p <= 0.01.
* **Comparison:** `cgr_grid_compare` maps every flagged 9-bin box to its 4-bin parent and asks whether the
  parent is flagged in the same direction, not flagged ("hidden by merging") or flagged the other way
  ("reversed by merging").

```bash
cd build
./cgr_run ../configs/eq_9bin_depth_mag.ini
./cgr_run ../configs/eq_4bin_depth_mag.ini
cd ..
for o in 2 3; do ./build/cgr_grid_compare fine=results/eq_9bin_depth_mag coarse=results/eq_4bin_depth_mag \
  map=1:1,2:2,3:2,4:3,5:4,6:4,7:3,8:4,9:4 order=$o type=shuffle \
  "names=S/small,I/small,D/small,S/mid,I/mid,D/mid,S/large,I/large,D/large"; done
./build/cgr_grid_compare ... order=3 type=markov1 ...
```

## Results

### 1. Both grids show strong, real structure

| | 9 bins | 4 bins |
|---|---|---|
| Order 2: boxes flagged (shuffle) | 46 of 81 (1.6 by chance) | 14 of 16 (0.3 by chance) |
| Order 3: boxes flagged (shuffle) | 195 of 729 (14.6 by chance) | 58 of 64 (1.3 by chance) |
| Order 3: boxes flagged beyond one-step memory (markov1) | 76 of 729 (14.6 by chance) | 47 of 64 (1.3 by chance) |
| Order 3: PI real vs shuffled (chance level) | 27.1 (8.1) | 24.0 (2.7) |

The raw PI values cannot be compared across grids: with 729 boxes instead of 64 the chance level is three times
higher. What matters is that each grid is far above its own chance level.

### 2. What merging to four bins hides

| | shuffle, order 2 | shuffle, order 3 | markov1, order 3 |
|---|---|---|---|
| 9-bin boxes flagged | 46 | 195 | 76 |
| ... also visible in the 4-bin grid | 38 | 186 | 68 |
| ... hidden by merging | **8** | **5** | **7** |
| ... reversed by merging | 0 | **4** | **1** |
| 4-bin boxes flagged with no flagged 9-bin child | 0 | 3 | 5 |

Most of what the nine-bin grid finds is also visible, more weakly, in the four-bin grid. The nine-bin grid adds:

**(a) Pairs hidden by cancellation (order 2, strongest evidence).** "20-70 km, M <= 4.4" followed by
"20-70 km, M >= 5.0" occurs 0.79 times as often as in shuffled sequences (z = -5.8), and the reverse order 0.84 times
(z = -4.5). In the 4-bin grid both fall into "> 20 km small, then > 20 km M >= 4.5", which looks ordinary (x0.98),
because the opposite tendency of "20-70 km small, then 20-70 km M 4.5-4.9" (x1.05, preferred) cancels it.
Merging the two upper magnitude classes hides that small and large intermediate-depth events tend *not* to
alternate.

**(b) Where the clustering really is (sharper effect sizes).** Repetition of the same class is the dominant
pattern in both grids, but the nine-bin grid shows that it is concentrated in the M >= 5.0 classes:

| Pattern (time order) | 9 bins: obs/exp | 4-bin parent: obs/exp |
|---|---|---|
| S/large, S/large, S/large | **x19.3** | x6.4 (S/M >= 4.5 three times) |
| I/large, I/large, I/large | **x10.2** | x2.2 (> 20 km/M >= 4.5 three times) |
| S/large, S/large | x3.4 | x2.1 |
| I/large, I/large | x2.2 | x1.4 |
| S/small, S/small, S/small | x8.1 | x8.1 (same box) |

Runs of M >= 5.0 events at the same depth class (consistent with aftershock sequences of larger events) are
3 to 5 times stronger than the 4-bin grid suggests, because the 4-bin grid mixes them with the much more numerous
M 4.5-4.9 events.

**(c) Patterns hidden or reversed at order 3.** E.g. "I/large, S/large, I/large" is preferred (x2.5, 19 events,
z = +4.1) while its 4-bin parent is clearly avoided (x0.60, z = -9.7). These involve few events and |z| of 3-4,
and at order 3 about 15 of the 729 boxes are flagged by chance alone, so individually they are *suggestive*, not
established. Beyond one-step memory (markov1) the nine-bin-only patterns are all weak (|z| <= 3.2).

### 3. Conclusion

On real earthquake data the nine-bin square does not find "more structure" overall: pooling gives each 4-bin
box more data and more statistical power, and most patterns appear in both. Its gain is **resolution**: it
locates the structure (the clustering lives in the M >= 5.0 classes and is several times stronger there than the
4-bin picture shows) and it separates opposite tendencies that cancel when classes are merged (small vs large
events at 20-70 km). This is the practical case for multi-bin driven IFS: when the classes being merged behave
differently, a 4-bin analysis can report "nothing unusual" where there is a clear effect.

## Caveats

* **Fixed depths.** 81 % of the "<= 20 km" events have a depth of exactly 10 km and 60 % of the "20-70 km" events
  exactly 30, 33 or 35 km. These are often default depths for poorly constrained events, so the depth classes
  partly record *how* depth was determined, which can itself vary in runs (by network or period). A robustness
  check with freely determined depths only would strengthen the depth-related conclusions.
* **Magnitude scales.** 90 % of the magnitudes are mb; the rest are Mw, Ms and others. Mixing scales mostly
  affects events near the M 5.0 edge.
* **Multiple testing.** p <= 0.01 per box; the expected number of false alarms is given next to every count.
  Patterns with |z| below about 3.5 should be reported as suggestive.
* **Surrogates.** Shuffling destroys all memory, including aftershock clustering; markov1 keeps one-step memory
  and is the more conservative test. Both are reported.

## Files

* `results/eq_9bin_depth_mag/`, `results/eq_4bin_depth_mag/`: full outputs (`summary.txt`, reports, surrogate tests)
* `.../arrays/all_order{2,3}.svg`: PC plots; `all_order{2,3}_obs_exp.svg`: observed/expected (red = preferred,
  blue = avoided), the clearest figures for comparing the two grids
* `results/eq_9bin_depth_mag/grid_compare/`: the comparison tables (`.md`) and every flagged box (`.csv`)
