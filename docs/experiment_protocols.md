# Experiment protocols (Stage 2 and Experiment C)

All commands run from the project root after `make`. Create output folders first (`mkdir -p stage2 c`).

## Stage 1 add-ons (cheap, for the write-up)
```
build/membership --targets ac19=data/AC19.txt --targets ac1m=data/AC1M.txt --cap 24 --stats-only
```
Record: classes per source, classes with total length <= 22 and <= 24, the length histogram. This is the *power* of the
null result: only classes short enough to lie inside the explored component can ever be hit. Also state that AK(3)'s own
H3 class is absent from both datasets (a depth-0 hit would have been reported).

## Stage 2 - completion on a solvable start (positive control)
A start whose class is AC-trivial must hit many dataset classes. Completion needs the TARGET to be solvable, so never use
targets from AK(3)'s own class for this (they are unsolved by definition).
```
build/membership --targets ac19=data/AC19.txt --targets ac1m=data/AC1M.txt --pres data/ak2.txt \
   --cap 20 --max-depth 4 --max-hits 300 --complete --complete-max 40 --solve-time 20 \
   --complete-out stage2/ak2 --report stage2/ak2.tsv
for f in stage2/ak2/*.moves; do build/ac_check data/ak2.txt "$f" | tail -1; done | sort | uniq -c
```
Repeat with `--pres data/ms3.txt` and `data/ms4.txt`. Record: hits, attempted, completed, failure reasons ("target not solved
within budget" vs anything starting with "internal"), path length distribution, and compare to greedy+shorten from the
start alone. Any "internal" failure or an `ac_check` result other than PASS is a bug to report.
Expected: most hits complete (AC-19 targets are short); lengths well above the direct greedy path.

## Controls for the AK(3) null result
```
build/census component --cap 22 --edges full          # same size as GS (246,856)? then the edge restriction costs nothing
build/membership --targets ac19=... --targets ac1m=... --pres data/P1.txt --cap 24     # other open length-14 classes
build/membership --targets ac19=... --targets ac1m=... --pres data/P2.txt --cap 24
```
## Raising the cap (the real extension)
Within a fixed cap the component is the component, so searching deeper from the target side adds nothing; only the cap and
the target set matter. Run `--cap 25`, `--cap 26` (about 12M states, roughly 1.2 GB and 15 min at the measured ~100 bytes per
state), then 27 if RAM allows. Hard AC-1M targets (length up to 30) are the plausible hits, and the bottleneck of AK(3) is at
least 27, so caps below 27 can only hit targets that are themselves hard.

## Experiment C - the AK(3) cluster inside the SAIR pool
```
sh tools/fetch_official_data.sh                                  # pinned ac.jsonl, line count, sha256, converted pool
build/membership --pool official=data/official/pool.txt --cap 24 --stats-only     # distinct classes among 10,115 entries
build/membership --pool official=data/official/pool.txt --cap 13 --max-depth 0 --max-hits 1000 --report c/depth0.tsv
build/membership --pool official=data/official/pool.txt --cap 22 --max-hits 1000 --report c/cap22.tsv
```
- depth-0 hits: identical to AK(3) up to rotation, inversion, order and signed permutation (ac-00399 must be among them;
  compare the count with the reported 47).
- hits at depth > 0 (cap 22/24): pool entries AC-equivalent to AK(3) through a bounded path; the report lists depth and
  primitive moves.
- Transfer: `align_to` (bridge.hpp) gives exact moves between any two same-class presentations, so one trivialization of
  the class would transfer to every member at the cost of two alignments.
- Record per entry: id, depth, primitive moves from AK(3), whether it lies in the cap-22 component.

## What to log for every run
Command line, git/commit or zip date, machine (RAM), wall time, states explored, target counts, hits, and for completions the
`ac_check` output. Keep failures; they are results.
