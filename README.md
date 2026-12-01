# Andrews–Curtis toolkit

Code and results from my entry to the SAIR Andrews–Curtis Challenge. The project has two parts that share one engine:

- a competition pipeline: greedy search over the official pool, path shortening, and Discovery Track submission files
  for the AC and Stable AC boards;
- three experiments around AK(3) = ⟨x, y | x³ = y⁴, xyx = yxy⟩: a census of its neighbourhood (A), a search of its
  bounded component against the AC-19 and AC-1M datasets (B), and a look at which official pool problems belong to the
  same class (C).

## Verification

The move set, targets and limits follow the official verifier README (SAIR repository, commit `a0fd6e6`). I checked the
toolkit against the official materials in three ways:

- Firstly, the official Python verifier runs on my machine: all 63 golden vectors pass, and the sample submission is accepted
  with `ok: true` on both the AC and the Stable AC challenge.
- `tools/pool_convert.py` reads the official `ac.jsonl` (10,115 problems, SHA-256 in `docs/DATA_SOURCES.md`). Checked
  against the official `manifest.json`, all 10,115 converted presentations match the official integer words exactly.
- Every path the toolkit produces is replayed by `ac_check` (C++) and by `tools/sair_official.py`, an independent Python
  re-implementation of the published replay rules. 300 random paths give identical results in both.

I have not yet run any of my own solution paths through the official verifier. The Stage 2 paths below start from
presentations that are not pool problems, so the official manifest cannot check them.

## Results

All component sizes are measured on canonical classes (rotation, inversion and relator order, "H1"). Target lookups
also quotient by the 8 signed permutations of x and y ("H3"). "GS edges" means only products with cancellation at the
junction; "full edges" means all rotation products.

### A. Neighbourhood census of AK(3)

The bounded-component counts reproduce three published values exactly (Carreras 2026): AK(3) up to total length 24
has 1,532,732 states, P1/P6 has 135,892 and P2/P5 has 168,304. Using the 14 official moves directly, depth 5 reaches
132,475 raw states but only 11,513 classes. Tables are in `docs/experiment_A_results.md`.

### B. AK(3) against AC-19 and AC-1M

The two datasets hold 1,276,689 presentations (140,535 + 1,136,154), which reduce to 675,567 distinct classes. 256,046
of them have total length at most 22, so only those can appear in a cap-22 search.

No dataset class lies in AK(3)'s component, either at cap 22 with full edges (257,488 states) or at caps 22 and 24
with GS edges (up to 1,532,732 states). AK(3) itself is not in either dataset.

The edge restriction matters a little. At cap 22 the full edge set finds 10,632 more states than GS (about 4%), all at
total length 19 to 22. So the cap-22 result holds for full edges, while the cap-24 result is for GS edges only.

To check that the pipeline would have found a trivialization if a hit had occurred, I ran it on starts that are known
to be AC-trivial (AK(2), MS(3,w*) and MS(4,w*)). Every hit there was turned into a full path to (x, y): align, solve
the target with greedy search, map the path back through the signed permutation, clean up. All 120 attempts completed
and all 120 paths passed `ac_check`.

This null result is about a bounded slice of AK(3)'s class. It says nothing for or against AK(3) being AC-trivial; any
trivialization has to pass through total length at least 27 (Fagan), which is above these caps.

### C. The AK(3) class in the SAIR pool

The 10,115 pool problems reduce to 8,711 distinct classes. Only one of them is AK(3) itself up to symmetry, and that
is ac-00399.

Within AK(3)'s cap-22 component (GS edges), 26 pool problems turn up, each with an explicit AC path from AK(3) that
the engine replays (6 to 208 moves, peak total length 29):

ac-00137, ac-00320, ac-00399, ac-00692, ac-00724, ac-01083, ac-01519, ac-01558, ac-02255, ac-02842, ac-02910, ac-02976,
ac-03824, ac-04288, ac-04300, ac-05286, ac-05319, ac-05938, ac-05983, ac-06194, ac-06257, ac-06417, ac-07056, ac-07474,
ac-07807, ac-08954

These problems are AC-equivalent to AK(3), so a trivialization of any one of them would solve all 26. Since AK(3) is
known to be stably AC-trivial (Shehper et al. 2024), so are they; the ordinary AC question remains open. The report
lists one id per class and uses GS edges, so 26 is a lower bound.

Raw output: `results/C_depth0.tsv`, `results/C_cap22.tsv`, `results/B_full_cap22.tsv`.

## Layout

```
src/    C++17; headers are shared, each .cpp is its own program
  ac_engine.hpp      words, presentations, the 14 official moves, official ids, I/O
  greedy_core.hpp    canonical forms, neighbours with exact move cost, greedy solver
  shorten.hpp        path shortening (windowed Dijkstra)
  symmetry.hpp       signed permutations, H1/H3 keys
  bridge.hpp         turns a hit into a full path: alignment, mapping, replay
  targets.hpp        target table for datasets and pool files
  ac_check.cpp       replay checker (PASS/FAIL against (x, y))
  greedy.cpp         single-presentation solver
  batch.cpp          pool runner
  bidir_raw.cpp      raw bidirectional BFS on the 14-move graph (calibration)
  census.cpp         Experiment A
  membership.cpp     Experiments B and C
  test_engine.cpp    engine self-tests
tools/  Python 3, standard library only
  pool_convert.py    official JSONL -> pool file, with manifest cross-check
  sair_official.py   independent replay of the published spec
  make_submission.py batch output -> submission files
data/   small test presentations (AK(2), AK(3), ac-00399, MS(n,w*), P1, P2, P5, P6)
docs/   experiment A tables, data sources and protocols
```

## Building and running

```
make              # builds into build/
make test         # self-tests
make regress      # reproduces the three published component sizes (~1 min)
```

Competition pipeline:

```
python3 tools/pool_convert.py ac.jsonl -o pool.txt --sort-by-length --check-manifest manifest.json
build/batch pool.txt --out-dir out --shorten --threads 4 --max-discovered 2000000 --time-limit 20
python3 tools/make_submission.py --pool pool.txt --out-dir out --sub-dir subs
PYTHONPATH=competition/tools python3 -m verifier --manifest competition/tools/verifier/data/manifest.json --submission subs/<file>.txt --pretty
```

Experiments:

```
build/census component --cap 24                                                          # A
build/membership --targets ac19=AC19.txt --targets ac1m=AC1M.txt --cap 22 --edges full     # B
build/membership --pool official=pool.txt --cap 22 --max-hits 1000 --report hits.tsv       # C
```

AK(3) is the default start for `membership`; use `--pres file` or `--ak N` for others. Decompress `AC1M.txt.gz` first.
The last line `membership` prints always says "cancelling-junction edge set", whatever `--edges` is; the component
size printed above it is the reliable indicator. A cap-22 run takes about 30 s; cap 24 needs about 150 MB of memory.

## Open work

Higher caps for AK(3) (25 to 27, which needs a more compact visited table), the cap-24 search with full edges, and the
same dataset search started from P1 and P2 as controls.
