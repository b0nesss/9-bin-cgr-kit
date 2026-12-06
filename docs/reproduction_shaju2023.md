# Reproducing Shaju, Kamal & Panwar (2023) with cgrkit

**Paper:** C. Shaju, Kamal, A. Panwar, *Seismic trends in Indian plate: a study on epicentral characteristics
by using a driven iterated function system*, Chaos, Solitons and Fractals 173 (2023) 113680.

**Why:** before trusting the new nine-bin results, the toolkit is run in its 4-bin mode (k = 2) on the same
real data as the paper. If it reproduces the published numbers, the implementation of point generation, PC
arrays, box addresses, segmentation and the Proximity Index is confirmed on real data. This is separate from,
and in addition to, the independent `cgr_verify` check.

## How to rerun

```bash
# 1. data (already in data/usgs_raw/): USGS FDSN event service, 1975-01-01 to 2018-12-31,
#    5S-36N, 56E-100E, M >= 3.5, CSV, in three requests (the service returns at most 20,000 events each)
# 2. zones as in the paper (Section 3)
./build/prepare_usgs_zones data/usgs_indian_plate_1975_2018.csv data/usgs_raw/*.csv
# 3. analysis
cd build && ./cgr_run ../configs/paper_4bin_usgs.ini      # -> results/paper_4bin_usgs/
```

The catalogue was downloaded on 2026-12-06. USGS revises old events now and then, so a later download can
differ by a few events.

## 1. Data and zones

| | Paper | cgrkit | Difference |
|---|---|---|---|
| Events in the four zones | 19,640 | 19,656 | +16 (0.08 %) |
| Zone 1 CIR | 3,361 (17.11 %) | 3,363 (17.11 %) | +2 |
| Zone 2 NH | 3,313 (16.87 %) | 3,318 (16.88 %) | +5 |
| Zone 3 NEH | 3,375 (17.18 %) | 3,367 (17.13 %) | -8 |
| Zone 4 BA | 9,591 (48.53 %) | 9,608 (48.88 %) | +17 |
| Events with M > 7 | 22 | 22 (same dates) | 0 |
| Subseries after merging aftershocks | 19 | 19 (same dates) | 0 |
| Events in the last subseries (SSQ 19) | 1,601 | 1,601 | 0 |

The small differences come from catalogue revisions since the paper and from the zone boxes in the paper
overlapping at 15.0-15.2 N (15 events; assigned to BA here, see `examples/prepare_usgs_zones.cpp`).

**Subseries.** The paper merged aftershocks "by considering aftershocks and duration between aftershocks". No
single rule reproduces its choice: the two 1988 NEH events (92 days apart) were merged, but the 2004-12-26 and
2005-03-28 BA events (also 92 days apart) were not. The config therefore lists the paper's 18 cut events
explicitly (`[segment] type = cuts`). The rule "merge if the next M > 7 event is in the same zone within
100 days" (`merge_if_same = zone`) gives 17 subseries instead, differing at 2005-03-28 and 2012-04-11.

## 2. Pattern tables (whole sequence, 1975-2018)

Most frequent box addresses (paper Table 1b vs cgrkit, absolute counts):

| Order 3 | Paper | cgrkit | | Order 6 | Paper | cgrkit |
|---|---|---|---|---|---|---|
| 444 | 5,369 | 5,379 | | 444444 | 3,906 | 3,907 |
| 222 | 975 | 975 | | 222222 | 571 | 570 |
| 111 | 862 | 856 | | 111111 | 429 | 421 |
| 443 | 510 | 510 | | 344444 | 135 | 135 |
| 344 | 509 | 509 | | 444443 | 123 | 123 |
| 434 | 484 | 486 | | 434444 | 114 | 115 |
| 333 | 468 | 465 | | 444441 | 111 | 112 |
| 441 | 416 | 418 | | 444434 | 106 | 108 |
| 244 | 404 | 403 | | 333333 | 101 | 101 |

Least frequent (paper Table 1a): order 3 `123` 75 (paper 75), order 4 `3212` 12 (paper 12). Orders 4 and 5 agree
to within a few counts in the same way (see `results/paper_4bin_usgs/reports/`).

Per subseries (paper Table 2), e.g. SSQ 19 (2015-05-12 to 2018-12-31): `444` 165, `333` 84, `344` 57, `443` 52
in both; SSQ 1: `444` 275 (paper 272), `111` 136 (139), `222` 82 (81).

**Order-5 "forbidden" addresses.** The paper's three, `31231`, `12312` and `12132`, are empty here too. Three
more are also empty in this catalogue (`12213`, `21332`, `33212`). See section 4 for what this means.

## 3. Proximity Index vs the latest period (paper Fig. 10)

| SSQ | n | order 3 | order 4 | order 5 | Paper (order 3, read from Fig. 10) |
|---|---|---|---|---|---|
| 1 | 2,459 | 13.8 | 21.8 | 39.2 | ~14 |
| 2 | 2,012 | 16.1 | 24.8 | 42.0 | ~16 |
| 6 | 621 | 20.4 | 33.6 | 58.4 | ~20.5 |
| 7 | 2,483 | 81.0 | 82.1 | 84.1 | ~81 |
| 18 | 168 | 85.8 | 91.9 | 97.1 | ~86 |

All 18 values are in `results/paper_4bin_usgs/compare/proximity_index_vs_S19.csv`, and the chart is
`proximity_index_vs_S19.svg`. The paper's conclusion is reproduced: the latest period (SSQ 19) is most
similar to SSQ 1 (1975-1988), then SSQ 2 and SSQ 6.

## 4. What the extra statistics add

The toolkit adds three checks that the paper did not have. They do not change the reproduction, but they
change how strongly some results can be stated.

1. **The PI has a chance level.** Two random sequences with the same symbol frequencies and the same lengths
   already differ. For SSQ 1 vs SSQ 19 the chance level is 8.8 at order 3, so the real PI (13.8) is 5 above it.
   For short subseries the chance level is high: SSQ 11 (101 events) has PI 37.2 against a chance level of 31.9,
   and at order 5 most short subseries are within a few points of chance (e.g. SSQ 15: 76.1 vs 71.7). Order-5
   comparisons of short subseries should therefore not be interpreted. (Chance levels are in brackets in
   `summary.txt` and dashed in the chart.)
2. **The earthquake sequence has real structure.** Against 200 shuffled copies (same zone frequencies, order
   destroyed) the order-3 PI is 30.5, while shuffled copies differ from each other by only 2.7. Against
   sequences that keep one-step memory (markov1) it is still 14.5 vs 2.9, so there is structure beyond
   "which zone follows which".
3. **"Forbidden" patterns need a chance level too.** Under independent symbols each of the paper's three
   order-5 addresses is expected only 2.8 times, so each is empty by chance with probability e^-2.8 = 6 %. With
   over a thousand boxes, several such empty boxes are expected, and the tool does not flag them as forbidden
   (`min_expected = 5`). At order 6, 11 empty boxes *were* expected at least 5 times, which looks significant
   against independence; but against sequences with one-step memory most of them are no longer surprising
   (e.g. box `241434`: p = 0.40), i.e. they are explained by short-range clustering such as aftershock bursts,
   not by a deeper rule.

These checks carry straight over to the nine-bin analysis.
