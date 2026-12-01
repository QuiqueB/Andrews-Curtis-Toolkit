# Experiment A – AK(3) neighbourhood census (measured)

Start state: AK(3) = ⟨x,y | xyx = yxy, x³ = y⁴⟩, total length 13. Engine: `src/census.cpp`.
Timings are from a single-core sandbox and only indicate scale.

## A1. Primitive expansion (14 official moves on raw states)

Raw states are exact ordered pairs of freely reduced words. "H1/H3 classes" are counted after cyclic reduction.
H1 = rotation + inversion + relator order; H3 additionally quotients by the 8 signed permutations.

| depth | layer (new raw) | cumulative raw | branching | gen/state | new H1 | cum H1 | cum H3 | min len | max len | max relator |
|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 1 | 1 | – | – | – | 1 | 1 | 13 | 13 | 7 |
| 1 | 14 | 15 | 14.00 | 14.00 | 4 | 5 | 5 | 13 | 20 | 13 |
| 2 | 145 | 160 | 10.36 | 14.00 | 24 | 29 | 29 | 13 | 33 | 20 |
| 3 | 1,389 | 1,549 | 9.58 | 14.00 | 160 | 189 | 185 | 13 | 53 | 33 |
| 4 | 12,905 | 14,454 | 9.29 | 14.00 | 1,228 | 1,417 | 1,381 | 13 | 86 | 53 |
| 5 | 118,021 | 132,475 | 9.15 | 14.00 | 10,096 | 11,513 | 11,311 | 13 | 139 | 86 |

Reading: after five moves there are 132,475 raw states but 11,513 H1 classes (about 11.5× fewer). At depth 1 the 14
moves reach only 4 new classes, because the 2 inversions and 8 conjugations stay inside the class; only the 4
multiplications change it. Raw lengths grow quickly (conjugation lengthens non-reduced words).

## A2. Canonical graphs (H1 states, total-length cap 40)

Cancelling-junction products only (GS):

| depth | layer | cumulative H1 | cum H3 | gen/state | min len | max len | max relator |
|---|---|---|---|---|---|---|---|
| 1 | 38 | 39 | 21 | 42.0 | 15 | 18 | 11 |
| 2 | 1,402 | 1,441 | 729 | 70.5 | 15 | 27 | 16 |
| 3 | 90,785 | 92,226 | 46,156 | 128.3 | 15 | 39 | 25 |
| 4 | 955,918 | 1,048,144 | 524,160 | 56.3 | 15 | 40 | 29 |
| 5 | 5,365,979 | 6,414,123 | 3,203,641 | 41.9 | 14 | 40 | 31 |

All rotation products (symmetric set):

| depth | layer | cumulative H1 | cum H3 | gen/state | min len | max len | max relator |
|---|---|---|---|---|---|---|---|
| 1 | 84 | 85 | 45 | 168.0 | 15 | 20 | 13 |
| 2 | 10,879 | 10,964 | 5,514 | 312.0 | 15 | 33 | 20 |
| 3 | 930,408 | 941,372 | 470,879 | 271.5 | 15 | 40 | 29 |

Reading: the symmetric set generates roughly 2–4× more neighbours per state than the cancelling set. The H3 quotient
removes about half of the H1 classes (not 8×): the 8 images of AK(3) already collapse to 4 H1 keys.
The fall in gen/state at depths 4–5 for GS is the length cap (40) starting to bind.

## A3. Bounded component of AK(3) (regression against Carreras 2026)

Cancelling-junction edges, H1 key, states with total length ≤ cap:

| cap | 16 | 18 | 20 | 22 | 24 |
|---|---|---|---|---|---|
| states | 40 | 2,128 | 38,612 | 246,856 | **1,532,732** |

By total length at cap 24: 13:12 14:40 15:556 16:592 17:3,200 18:3,688 19:18,776 20:20,380 21:106,224 22:114,844
23:603,292 24:661,128. Literature value for "AK(3) side, total length below 25": 1,532,732 (exact match).

Length-14 Miller–Schupp presentations (MS(2,w)), cap 24: P1 = P6 = 135,892 and P2 = P5 = 168,304, both matching the
published counts; each pair shares one component.

## A4. Symmetry audit of the GS edge relation

Over 400 sampled states near AK(3) (cap 24): 4,208 GS edges, of which 4,197 (99.7%) have a GS reverse; 1,353
non-cancelling-only products, 100% of which have a GS reverse. Over 300 states near P2 (cap 26): 3,457 GS edges,
3,448 (99.7%) symmetric; 2,054 non-cancelling products, 100% with a GS reverse. So the cancelling relation is
almost symmetric and the same generator can be used on both sides of a bidirectional search; the ~0.3% exceptions
matter only for exhaustiveness claims.

## What this does and does not show

- Canonicalisation works: ~11.5× at depth 5 (primitive), and our generator reproduces three published counts exactly.
- These are statements about the cancelling-junction graph on canonical classes. They are not proofs about all AC paths.
- The census says nothing about whether AK(3) is AC-trivial.
