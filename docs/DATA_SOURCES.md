# Data sources (saved for future experiments)

## SAIR official problem database (pinned)

- File: `competition/problems/ac.jsonl`, 10,115 lines `{"challenge_id": "ac-NNNNN", "description": "<x, y | ... >"}`
- Pinned commit: `a0fd6e6f52d82c93ccc06ab91d81e8fa3678256e`
- Browse: https://github.com/SAIRcompetition/Andrews-Curtis/blob/a0fd6e6f52d82c93ccc06ab91d81e8fa3678256e/competition/problems/ac.jsonl
- Raw (standard GitHub pattern, not tested from the build sandbox, which has no network):
  https://raw.githubusercontent.com/SAIRcompetition/Andrews-Curtis/a0fd6e6f52d82c93ccc06ab91d81e8fa3678256e/competition/problems/ac.jsonl
- Download and check with `sh tools/fetch_official_data.sh` (prints line count and sha256; record the hash below).
- sha256 of the downloaded file: _(fill in after the first download)_

Facts to verify against that file (user-reported, not confirmed by the build sandbox):
- `ac-00399` is AK(3) written differently. The relators used in `src/bidir_raw.hpp` are
  `y^-1 x^-1 y^-1 x y x` and `y^-4 x^3`. Our tools confirm that THIS presentation is in the same H3 (indeed H1) class as
  AK(3), with identical bounded-component sizes (2,128 at cap 18; 246,856 at cap 22). What still needs checking is that
  the official line for `ac-00399` parses to exactly these words (`pool_convert.py --check-manifest`).
- "47 pool presentations equivalent to AK(3) up to signed permutations": check with
  `build/membership --pool official=pool.txt --cap 13 --max-depth 0` (hits at depth 0 are exactly the entries whose
  H3 class equals AK(3)'s). Note that same-H3-class entries are the same presentation up to rotation, inversion, order and
  signed permutation; entries merely AC-equivalent to AK(3) by a longer path will not show up at depth 0.

## Datasets for Experiment B (AC-19, AC-1M)

- Source: the ACSolverX companion repository of "The Two-Hump Problem" (Math-AI-Caltech/ACSolverX), `data/` folder:
  AC19.txt (about 140k presentations) and AC1M.txt.gz (about 1.1M presentations, length <= 30).
- Line format: one Python list per line, zero padded, relator 0 in the first half and relator 1 in the second
  (24 slots each). Parsed by `src/targets.hpp` (`--slots N` overrides the block size).
- The files contain presentations only, no paths.

## Literature numbers used as regression targets
- AK(3) side, total length < 25: 1,532,732 states; P1/P6: 135,892; P2/P5: 168,304 (Carreras 2026, arXiv 2607.23611).
- Fagan (UCSB 2025) thesis: greedy first-expansion counts for AK(3) at lengths 15-22; MS(7,w*) in under 20,000 nodes.

SHA-256 of ac.jsonl: 0A3CC8DC4673A0504F95B4954C8448E7CCEDAE3713B217D0803D18F5784D867B
