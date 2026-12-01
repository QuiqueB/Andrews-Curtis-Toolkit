# Andrews–Curtis toolkit (SAIR ACC challenge + AK(3) experiments)

Everything here was built and tested in one session. Two goals share one engine:

1. Competition pipeline – solve pool presentations with greedy search, shorten the paths, and emit
   verified Discovery Track submissions for the AC and Stable AC boards.
2. AK(3) experiments – A: neighbourhood census; B: multi-target search against AC-19/AC-1M; C: the
   AK(3)-equivalent class inside the SAIR pool.

## Results at a glance

All numbers below were measured with the code in this repository (Windows build, g++ -O2 -std=c++17). Edge sets: **GS**
= cancelling-junction products only, **full** = all rotation products. Component sizes use the H1 key, so they are
comparable with the literature.

**Experiment A. Neighbourhood census of AK(3).** Our bounded-component counts reproduce three published values exactly
(AK(3) at total length <= 24: 1,532,732; P1/P6: 135,892; P2/P5: 168,304; Carreras 2026). Details in
`docs/experiment_A_results.md`. With 14 official moves, depth 5 has 132,475 raw states but only 11,513 H1 classes
(about 11.5x fewer); the 8 signed-permutation images of AK(3) collapse to 4 H1 keys and 1 H3 key.

**Experiment B. Multi-target search of AK(3)'s bounded component against AC-19 and AC-1M.**
- Datasets: 140,535 (AC-19) + 1,136,154 (AC-1M) = 1,276,689 lines, 0 rejected, **675,567 distinct H3 classes**.
  Of these, 256,046 have total length <= 22 (116,183 from AC-19, 139,863 from AC-1M); only classes that short can lie
  inside a cap-22 component, so this is the power of the test.
- **Result: 0 hits.** AK(3)'s component contains no dataset class at cap 22 over the full edge set (257,488 states),
  and none at caps 22 and 24 over the GS edge set (1,532,732 states at cap 24). AK(3) itself is not in either dataset.
- **Edge-restriction control.** At cap 22 the full edge set gives 257,488 states against 246,856 for GS (+10,632, +4.3%).
  The extra states all have total length 19-22 (lengths 13-18 are identical). The null result at cap 22 therefore
  holds for the full edge set; the cap-24 null result is stated for GS edges only.
- **Stage 2 (positive control for the completion pipeline).** On starts known to be AC-trivial (AK(2), MS(3,w*),
  MS(4,w*)), every attempted completion (dataset hit -> exact alignment -> greedy solution of the target -> path mapped
  through the signed permutation -> cleanup to (x,y)) was replay-checked: **120 of 120 completed, 120 of 120 PASS** with
  the C++ `ac_check`. This shows the pipeline would have produced a verified trivialization had a hit occurred.
- Reading the null result: it is a bounded statement about a finite slice of AK(3)'s class (total length <= 22 or 24) and
  about the dataset classes short enough to lie in it. It is not evidence for or against AC-triviality of AK(3).
  Any trivialization of AK(3) must pass through total length >= 27 (Fagan), above these caps.

**C. The AK(3) class inside the SAIR pool (10,115 official problems, commit a0fd6e6).**
- The pool has **8,711 distinct H3 classes** (1,404 duplicate lines); 2,133 have total length <= 24 and 1,431 <= 22.
- **Depth 0** (equal to AK(3) up to rotation, inversion, relator order and signed permutation): exactly one class
  among the 9 pool classes of total length <= 13, and **ac-00399** is the entry.
- **Cap 22** (component of 246,856 states, GS edges): **26 distinct pool ids** appear, with 196 (id, signed
  permutation) hit rows. Each has a forward AC path from AK(3), replayed by the engine, of 6 to 208 primitive moves, at
  BFS depth 0 to 31, with peak total length 29 and peak relator length 20 along the path. The listed ids are:
  ac-00399, ac-00137, ac-00320, ac-00692, ac-00724, ac-01083, ac-01519, ac-01558, ac-02255, ac-02842, ac-02910, ac-02976,
  ac-03824, ac-04288, ac-04300, ac-05286, ac-05319, ac-05938, ac-05983, ac-06194, ac-06257, ac-06417, ac-07056, ac-07474,
  ac-07807, ac-08954.
- Consequence: these pool problems are AC-equivalent to AK(3), so a trivialization of AK(3) (or of any one of them)
  would solve all 26 at once, through `align_to` (bridge.hpp). Since AK(3) is stably AC-trivial (Shehper et al. 2024), the
  stable versions of these presentations are covered by that theorem; the standard (non-stable) question stays open.
- The count 26 is the number of distinct ids in the report. The report lists the first origin id of each class, so
  other pool ids that duplicate a hit class may exist; 26 is a lower bound for the class, measured on GS edges.
- Raw data: `results/C_depth0.tsv`, `results/C_cap22.tsv`, `results/B_full_cap22.tsv`.

**Not done / limits.** The official verifier was not run in the build environment (no network); `ac_check` and the Python
replay `tools/sair_official.py` (a re-implementation of the published spec) are the checks used. Caps above 24 for AK(3),
the P1/P2 controls against the datasets, and a compact visited table are open work (see the end of this file).

## Layout

```
src/    C++17 (headers are shared; each .cpp is one program)
  ac_engine.hpp     words, presentations, the 14 official moves (+MULI), inverses, official ids, targets, I/O
  greedy_core.hpp   canonical forms, substitution neighbours + exact primitive cost, greedy solver, path builder
  shorten.hpp       path shortening: windowed Dijkstra on primitive cost + cheapest re-realisation of the tail
  symmetry.hpp      the 8 signed permutations, H1/H3 canonical keys, map_move
  bridge.hpp        hit -> path: exact alignment S -> phi(T) (incl. relator swap), path mapping through phi, assembly + replay
  targets.hpp       multi-target H3 table: AC-19/AC-1M lines and pool files, origin ids
  ac_check.cpp      trusted replay checker (PASS/FAIL against the strict target (x,y))
  greedy.cpp        single-instance CLI (greedy + optional shortening)
  batch.cpp         pool runner: threads, budgets, writes <id>.moves / <id>.core / results.csv
  bidir_raw.hpp/.cpp  raw bidirectional BFS on the exact 14-move graph (contributed by the user): short-path ground truth
  census.cpp        Experiment A: prim/gs/full census, bounded components (regression), GS symmetry audit
  membership.cpp    Experiment B step 1: component BFS + multi-target lookup + forward-path replay
  test_engine.cpp   engine self-tests
tools/  Python 3, standard library only
  pool_convert.py   official JSONL problems -> pool file (+ manifest cross-check)
  sair_official.py  independent replay of the published spec (ids 0-13, stabilise/destabilise 14-22)
  make_submission.py  batch output -> verified 500-line submission files for ac-N and sac-N
  gen_synthetic_dataset.py, regress.sh
data/   test presentations (AK(2), AK(3), ac-00399, MS(1), MS(7,w*), P1,P2,P5,P6) and demo files
docs/   experiment_A_results.md  (measured numbers for the write-up), DATA_SOURCES.md (pinned official database, datasets)
```

## Build and check

```
make            # builds into build/   (g++ -O2 -std=c++17 -pthread)
make test       # seconds: engine, symmetry, membership self-tests; Python self-tests
make regress    # ~1 min: reproduces 1,532,732 / 135,892 / 168,304 and an end-to-end greedy solve
```

## Competition pipeline

```
python3 tools/pool_convert.py ac.jsonl -o pool.txt --sort-by-length --check-manifest manifest.json
build/batch pool.txt --out-dir out --shorten --threads T --max-discovered 2000000 --time-limit 20
python3 tools/make_submission.py --pool pool.txt --out-dir out --sub-dir subs
# then run the OFFICIAL verifier on subs/submission_*.txt before uploading
```
Memory: each batch thread can hold `--max-discovered` states (about 200 bytes each).

## Experiments

```
build/census prim --depth 5                       # A: 14 official moves on raw states
build/census gs --depth 5 --cap 40                # A: cancelling-junction graph (canonical H1 states)
build/census full --depth 3 --cap 40              # A: all rotation products
build/census component --cap 24                   # A: regression (expect 1,532,732 for AK(3))
build/census audit --cap 24 --samples 400         # A: how symmetric is the GS edge relation
build/membership --targets ac19=AC19.txt --targets ac1m=AC1M.txt --cap 22 --edges full --report hits.tsv   # B (then --cap 24)
build/membership --targets ac19=AC19.txt --cap 22 --complete --complete-out paths/            # B, try to finish each hit
build/membership --pool pool=pool.txt --cap 24    # C: which pool entries lie in AK(3)'s component
```
Measured cost of a full run on a 300,000-line synthetic dataset: cap 22 = 12 s / 28 MB, cap 24 = 76 s / 153 MB (about 100
bytes per state, so cap 26 with ~13.5M states needs roughly 1.5 GB and ~10 min).
Datasets must be decompressed first (`AC1M.txt.gz` is not read directly). AK(3) is the default start; use `--ak N` or
`--pres file` for others. The closing sentence "under the cancelling-junction edge set" printed by `membership` is a fixed
string and ignores `--edges`; the component size printed above it is the reliable indicator.
`membership` keys the search by H1 (so component sizes match the literature) and looks every new state up by
H3 (quotient by the 8 signed permutations). It records the origin id of each hit and replays the forward path.

## Raw bidirectional search (bidir_raw) -- what it is for

```
build/bidir_raw --pres data/ms1.txt --out /tmp/p.moves     # exact shortest-ish primitive path, replay-verified
build/bidir_raw --ac00399 --max-nodes 3000000              # expected: node limit reached (open problem)
```
Measured: MS(1,w): 10 primitive moves (greedy + shortening gave 11); AK(2): not reached at 600,000 nodes per side;
ac-00399: not reached at 500,000 or 3,000,000 nodes per side (about 9x growth per level covers only ~6-7 moves per
side). It is a calibration and unit-test tool; deep searches use the canonical machinery. It returns the first
collision in a layer, so a path may exceed the true minimum by a move.

## Official-spec facts used (from the published verifier README; the official verifier was NOT run here)

- AC moves 0-13: 0/1 invert r0/r1; 2: r0·r1, 3: r0·r1⁻¹, 4: r1·r0, 5: r1·r0⁻¹; 6-9 conjugate r0 by
  x·x⁻¹, x⁻¹·x, y·y⁻¹, y⁻¹·y; 10-13 the same on r1. Target is exactly (x, y), order matters.
- Stable AC: ids 0-13 unchanged, 14 stabilise, 15+i destabilise relator i; target is the empty presentation.
  Any AC solution + [16, 15] is a stable solution; from a signed permutation, invert the negative relators first.
- Limits: 100,000 moves, total relator length 10,000, work 5,000,000. 500 lines per file, 40 uploads per day.
- Scoring: only the shortest verified path counts; tied teams split 2^(1-k).

## Validated results

- Census/regression: AK(3) bounded component (total length <= 24) = **1,532,732** states; P1/P6 = **135,892**;
  P2/P5 = **168,304**. All three match Carreras (2026) exactly. Greedy first-expansion counts match Fagan's
  thesis table for lengths 15-22 to within one.
- Bridge/completion: 500 random alignments replay exactly (about half need a relator swap); 16/16 planted hits on AK(2)
  and MS(3,w*) assembled into full (x,y) paths and verified by the independent Python replay.
- 300 random official-id paths: identical final states in the C++ engine and the Python replay.
- ac-00399 is in the same H3 class as AK(3) (membership hit at depth 0) with identical component sizes.
- Greedy solves AK(1), AK(2), MS(1..8, w*) (the latter in 149,089 expansions, 1,023 edges, as in the thesis).
  AK(3), AK(4) stay unsolved, as expected.

## Troubleshooting: "redefinition of ..." errors

- **Search code defined twice.** The bidirectional search lives in `src/bidir_raw.hpp`. If your `src/ac_engine.hpp` still
  contains the same code pasted into it (`ac00399`, `trivial2`, `state_key`, `BiSearchOptions`, `expand_layer`, ...),
  every one of those symbols is defined twice. Fix: replace `ac_engine.hpp` with the packaged one, or run
  `python3 tools/fix_engine_duplicates.py src/ac_engine.hpp` (keeps a `.bak`, safe to run twice).
- **Each `.cpp` is its own program** (each has its own `main` and its own private structs). Build them one at a time
  with `make`, never with a single command like `g++ src/*.cpp`.
- Quick self-check: every header compiles on its own and all of them compile together in any order.

## Known gaps / next steps

1. **Completion (built, `--complete`).** Bridge S -> phi(T) (exact, replay-checked, incl. relator swaps), solve T with
   greedy, map its path through phi, append the cleanup, replay from the start. Tested end to end on AK(2) and MS(3,w*)
   with planted targets (16/16 assembled; 500/500 random alignments exact) and re-verified with `sair_official.py`.
   Limit: T must be solvable by greedy within the budget; hard dataset targets need a stronger solver.
2. Backward frontier beyond depth 0 and multi-level bidirectional search (the GS relation is ~99.7% symmetric, so the
   same generator works on both sides; use `--edges full` when exhaustiveness claims matter).
3. `pool_convert.py` was checked against the real official file (10,115 of 10,115 lines parsed, `Presentation: <x, y | ... = 1; ... = 1>`); `--check-manifest` against the official manifest has not been run.
4. Compact visited tables (open addressing, 8-byte keys) for caps above 26.
5. Stable-side tools beyond "AC path + suffix": stabilisation shortcuts, Lisitsa/Shehper AK(3) sequences.