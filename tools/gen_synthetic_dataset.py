#!/usr/bin/env python3
"""gen_synthetic_dataset.py -- random presentations in the AC-19/AC-1M line format (24 slots per relator),
for timing and smoke-testing the multi-target loader. These are NOT AC-trivial presentations.
usage: python3 gen_synthetic_dataset.py out.txt [N=300000] [seed=1]"""
import random, sys

def red(w):
    o = []
    for a in w:
        if o and o[-1] == -a: o.pop()
        else: o.append(a)
    return o

out, n_lines = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 300000
random.seed(int(sys.argv[3]) if len(sys.argv) > 3 else 1)
n = 0
with open(out, "w") as f:
    while n < n_lines:
        a = red([random.choice([1, -1, 2, -2]) for _ in range(random.randint(4, 14))])
        b = red([random.choice([1, -1, 2, -2]) for _ in range(random.randint(4, 14))])
        if not a or not b: continue
        v = a + [0] * (24 - len(a)) + b + [0] * (24 - len(b))
        f.write("[" + ", ".join(map(str, v)) + "]\n"); n += 1
print(f"wrote {n} lines to {out}")
