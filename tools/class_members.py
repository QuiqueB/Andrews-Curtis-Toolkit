#!/usr/bin/env python3
"""class_members.py -- list every pool id that shares an H3 class (rotation, inversion, relator order,
signed permutation of x,y) with the given ids.  Standard library only.

usage: python tools/class_members.py data/official/pool.txt --ids ac-00399
       python tools/class_members.py data/official/pool.txt --from-report results/C_cap22.tsv
"""
import argparse, re, sys
from itertools import product

def free_reduce(w):
    out = []
    for a in w:
        if out and out[-1] == -a: out.pop()
        else: out.append(a)
    return out

def cyc_reduce(w):
    w = free_reduce(w)
    while len(w) >= 2 and w[0] == -w[-1]:
        w = w[1:-1]
    return w

def inv(w): return [-a for a in reversed(w)]

def canon_rel(w):
    w = cyc_reduce(w)
    if not w: return ()
    best = None
    for v in (w, inv(w)):
        for i in range(len(v)):
            r = tuple(v[i:] + v[:i])
            if best is None or r < best: best = r
    return best

def perms():
    for swap in (False, True):
        for s1, s2 in product((1, -1), repeat=2):
            yield swap, s1, s2

def apply_perm(w, p):
    swap, s1, s2 = p
    out = []
    for a in w:
        g = abs(a); sg = 1 if a > 0 else -1
        if g == 1: n, s = (2, s2) if swap else (1, s1)
        else:      n, s = (1, s1) if swap else (2, s2)
        out.append(n * s * sg)
    return out

def h3(rels):
    return min(tuple(sorted((canon_rel(apply_perm(r, p)) for r in rels))) for p in perms())

def load_pool(path):
    pool = {}
    for line in open(path, encoding="utf-8"):
        line = line.strip()
        if not line or line.startswith("#"): continue
        cid, rest = line.split(":", 1)
        a, b = rest.split("|")
        pool[cid.strip()] = [[int(t) for t in a.split()], [int(t) for t in b.split()]]
    return pool

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pool")
    ap.add_argument("--ids")
    ap.add_argument("--from-report")
    a = ap.parse_args()
    pool = load_pool(a.pool)
    ids = set(a.ids.split(",")) if a.ids else set()
    if a.from_report:
        ids |= set(re.findall(r"ac-\d{5}", open(a.from_report, encoding="utf-8").read()))
    if not ids: ap.error("give --ids or --from-report")
    keys = {cid: h3(r) for cid, r in pool.items()}
    classes = {}
    for cid, k in keys.items(): classes.setdefault(k, []).append(cid)
    total = set()
    for cid in sorted(ids):
        members = sorted(classes[keys[cid]])
        total.update(members)
        print(f"{cid}: class has {len(members)} pool id(s): {' '.join(members)}")
    print(f"\n{len(ids)} listed ids -> {len(set(keys[c] for c in ids))} distinct classes -> {len(total)} pool ids in total")

if __name__ == "__main__":
    main()
