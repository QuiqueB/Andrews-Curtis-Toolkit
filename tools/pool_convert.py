#!/usr/bin/env python3
"""pool_convert.py -- convert SAIR ACC problem files (JSON Lines) into the pool format read by batch.cpp.

INPUT   ac.jsonl / stable_ac.jsonl  (one JSON object per line: {"challenge_id": ..., "description": ...})
OUTPUT  one line per presentation:   <challenge_id>: <relator 0 letters> | <relator 1 letters>
        letters are signed ints (x=1, y=2, inverses negative), relators freely reduced.

DESCRIPTION GRAMMAR (inferred from the one documented example  "<x, y | x y = 1; y = 1>"  plus the stated
conventions: spaces mean multiplication, x^-1 is the inverse, 1 is the identity):
    <x, y | rel; rel>     rel  :=  word  |  word = word      (word = word is read as lhs * rhs^-1)
    word := tokens separated by spaces: x, y, x^k, y^k (k any integer, braces tolerated), or 1
The official guide ("Reading a problem" in competition/problems/README.md) may define more notation. If this
parser rejects a line it says so and never guesses; use --check-manifest to compare against the official
integer words in competition/tools/verifier/data/manifest.json.

usage:
  python3 pool_convert.py ac.jsonl -o pool.txt [--sort-by-length] [--max-length L] [--limit N] [--ids a,b,c]
  python3 pool_convert.py ac.jsonl -o pool.txt --check-manifest manifest.json
  python3 pool_convert.py --self-test
"""
import argparse
import json
import re
import sys
from typing import Dict, List, Optional, Tuple

TOKEN = re.compile(r"^([xy])(?:\^\{?(-?\d+)\}?)?$")
GLUED = re.compile(r"[xy](?:\^\{?-?\d+\}?)?|1")


def free_reduce(w: List[int]) -> List[int]:
    out: List[int] = []
    for a in w:
        if out and out[-1] == -a:
            out.pop()
        else:
            out.append(a)
    return out


def inverse(w: List[int]) -> List[int]:
    return [-a for a in reversed(w)]


def parse_word(text: str) -> List[int]:
    """'x y^-1 x' -> [1, -2, 1];  '1' or '' -> []"""
    out: List[int] = []
    for tok in text.split():
        pieces = [tok] if (TOKEN.match(tok) or tok == "1") else GLUED.findall(tok)
        if not pieces or "".join(pieces) != tok:
            raise ValueError(f"cannot parse token {tok!r}")
        for piece in pieces:
            if piece == "1":
                continue
            m = TOKEN.match(piece)
            if not m:
                raise ValueError(f"cannot parse token {piece!r}")
            letter = 1 if m.group(1) == "x" else 2
            e = int(m.group(2)) if m.group(2) is not None else 1
            out.extend([letter if e > 0 else -letter] * abs(e))
    return free_reduce(out)


def parse_description(desc: str) -> List[List[int]]:
    m = re.search(r"<([^<>]*)>", desc)          # official lines read "Presentation: <x, y | ... >"
    if not m:
        raise ValueError("description contains no <gens | relators>")
    left, sep, right = m.group(1).partition("|")
    if not sep:
        raise ValueError("missing '|'")
    gens = [g.strip() for g in left.split(",")]
    if gens != ["x", "y"]:
        raise ValueError(f"expected generators x, y; got {gens}")
    relators: List[List[int]] = []
    for rel in right.split(";"):
        if not rel.strip():
            continue
        if "=" in rel:
            a, b = rel.split("=", 1)
            w = free_reduce(parse_word(a) + inverse(parse_word(b)))
        else:
            w = parse_word(rel)
        relators.append(w)
    if len(relators) != 2:
        raise ValueError(f"expected 2 relators, got {len(relators)}")
    return relators


def fmt_line(cid: str, rels: List[List[int]]) -> str:
    return f"{cid}: {' '.join(map(str, rels[0]))} | {' '.join(map(str, rels[1]))}"


def load_manifest_words(path: str) -> Dict[str, List[List[int]]]:
    """Best effort: find every dict with 'challenge_id' and 'initial_relators' anywhere in the JSON."""
    with open(path, encoding="utf-8") as fh:
        data = json.load(fh)
    found: Dict[str, List[List[int]]] = {}

    def walk(o):
        if isinstance(o, dict):
            if "challenge_id" in o and "initial_relators" in o:
                found[o["challenge_id"]] = o["initial_relators"]
            for v in o.values():
                walk(v)
        elif isinstance(o, list):
            for v in o:
                walk(v)

    walk(data)
    return found


def self_test() -> None:
    assert parse_description("<x, y | x y = 1; y = 1>") == [[1, 2], [2]]          # the documented example
    assert parse_description("Presentation: <x, y | y^-1 y^-1 x x x = 1; x y = 1>") == [[-2, -2, 1, 1, 1], [1, 2]]
    assert parse_description("<x, y | x^-1 y^2 x = y^3; x = y x^2 y^-1>") == [
        free_reduce([-1, 2, 2, 1, -2, -2, -2]),
        free_reduce([1] + inverse([2, 1, 1, -2])),
    ]
    assert parse_description("<x, y | x^3 y^-4; x y x y^-1 x^-1 y^-1>") == [
        [1, 1, 1, -2, -2, -2, -2], [1, 2, 1, -2, -1, -2]]                           # AK(3) written out
    assert parse_description("<x, y | xy; y x^{-1}>") == [[1, 2], [2, -1]]           # glued / braced tolerated
    for bad in ["x y", "<x, z | x; y>", "<x, y | x; y; x>", "<x, y | x^a; y>"]:
        try:
            parse_description(bad)
        except ValueError:
            continue
        raise AssertionError("should have rejected " + bad)
    print("pool_convert.py self-test passed")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("jsonl", nargs="?")
    ap.add_argument("-o", "--out", default="-")
    ap.add_argument("--sort-by-length", action="store_true", help="shortest presentations first (cheap wins early)")
    ap.add_argument("--max-length", type=int, help="keep only presentations with total relator length <= L")
    ap.add_argument("--limit", type=int, help="keep only the first N after sorting/filtering")
    ap.add_argument("--ids", help="comma-separated challenge ids to keep")
    ap.add_argument("--check-manifest", help="compare parsed words with initial_relators in the official manifest.json")
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    if args.self_test:
        self_test()
        return 0
    if not args.jsonl:
        ap.error("jsonl file required")

    keep = set(args.ids.split(",")) if args.ids else None
    rows: List[Tuple[str, List[List[int]]]] = []
    bad = 0
    with open(args.jsonl, encoding="utf-8") as fh:
        for n, line in enumerate(fh, 1):
            if not line.strip():
                continue
            try:
                obj = json.loads(line)
                cid, desc = obj["challenge_id"], obj["description"]
                if keep is not None and cid not in keep:
                    continue
                rows.append((cid, parse_description(desc)))
            except (ValueError, KeyError, json.JSONDecodeError) as e:
                bad += 1
                if bad <= 5:
                    print(f"line {n}: skipped ({e}): {line.strip()[:120]}", file=sys.stderr)
    if bad:
        print(f"{bad} line(s) could not be parsed; the grammar in this script may need extending", file=sys.stderr)

    if args.check_manifest:
        words = load_manifest_words(args.check_manifest)
        if not words:
            print("manifest: found no challenge_id/initial_relators pairs (schema differs?)", file=sys.stderr)
        else:
            mism = [(cid, r, words[cid]) for cid, r in rows if cid in words and [list(x) for x in words[cid]] != r]
            missing = [cid for cid, _ in rows if cid not in words]
            print(f"manifest check: {len(rows) - len(mism) - len(missing)} match, {len(mism)} MISMATCH, "
                  f"{len(missing)} not in manifest", file=sys.stderr)
            for cid, mine, theirs in mism[:5]:
                print(f"  {cid}: parsed {mine}  manifest {theirs}", file=sys.stderr)
            if mism:
                return 3

    total = lambda r: len(r[1][0]) + len(r[1][1])
    if args.max_length is not None:
        rows = [r for r in rows if total(r) <= args.max_length]
    if args.sort_by_length:
        rows.sort(key=lambda r: (total(r), r[0]))
    if args.limit is not None:
        rows = rows[: args.limit]

    out = sys.stdout if args.out == "-" else open(args.out, "w", encoding="utf-8")
    out.write("# generated by pool_convert.py\n")
    for cid, rels in rows:
        out.write(fmt_line(cid, rels) + "\n")
    if out is not sys.stdout:
        out.close()
    if rows:
        lens = [total(r) for r in rows]
        print(f"wrote {len(rows)} presentations (total length {min(lens)}..{max(lens)})", file=sys.stderr)
    return 0 if not bad else 1


if __name__ == "__main__":
    sys.exit(main())