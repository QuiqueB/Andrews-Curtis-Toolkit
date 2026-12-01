#!/bin/sh
# Downloads the pinned official ac.jsonl, prints line count and sha256, converts it to a pool file and checks ac-00399.
# NOT tested in the build sandbox (no network there). Requires curl or wget.
set -e
COMMIT=a0fd6e6f52d82c93ccc06ab91d81e8fa3678256e
URL="https://raw.githubusercontent.com/SAIRcompetition/Andrews-Curtis/$COMMIT/competition/problems/ac.jsonl"
mkdir -p data/official
if command -v curl >/dev/null 2>&1; then curl -L -o data/official/ac.jsonl "$URL"; else wget -O data/official/ac.jsonl "$URL"; fi
echo "lines: $(wc -l < data/official/ac.jsonl)   (expected 10115)"
if command -v sha256sum >/dev/null 2>&1; then sha256sum data/official/ac.jsonl; else shasum -a 256 data/official/ac.jsonl; fi
python3 tools/pool_convert.py data/official/ac.jsonl -o data/official/pool.txt --sort-by-length
grep '^ac-00399:' data/official/pool.txt || echo "ac-00399 not found in the converted pool"
echo "next: build/membership --pool official=data/official/pool.txt --cap 13 --max-depth 0"
