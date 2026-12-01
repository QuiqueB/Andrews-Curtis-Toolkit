"""sair_official.py -- an INDEPENDENT re-implementation of the SAIR ACC Discovery replay, written from the
published verifier README (move table ac-r2-v1, stable spec sac-r8-v1, limits, replay pseudo-code).

It exists to cross-check the C++ engine: a path is only worth submitting if BOTH agree. It is NOT the
official verifier -- always also run the official one (competition/tools/verifier) before uploading.

Scope of the stable replayer: move ids 0-22 (the AC block, stabilize 14, destabilize 15-22). Ids 23-256
are rejected here; our solver never emits them.
"""
from typing import List, Optional, Sequence

MAX_PATH = 100_000
MAX_TOTAL = 10_000
MAX_WORK = 5_000_000

# ------------------------------------------------------------------ words (letters: 1=x, -1=x^-1, 2=y, -2=y^-1)


def free_reduce(w: Sequence[int]) -> List[int]:
    out: List[int] = []
    for a in w:
        if out and out[-1] == -a:
            out.pop()
        else:
            out.append(a)
    return out


def inv(w: Sequence[int]) -> List[int]:
    return [-a for a in reversed(w)]


# ------------------------------------------------------------------ AC block (ids 0-13), exactly the README table
# 0: r0<-r0^-1   1: r1<-r1^-1   2: r0<-r0 r1   3: r0<-r0 r1^-1   4: r1<-r1 r0   5: r1<-r1 r0^-1
# 6: r0<-x r0 x^-1   7: r0<-x^-1 r0 x   8: r0<-y r0 y^-1   9: r0<-y^-1 r0 y
# 10..13: the same four conjugations on r1
_CONJ_LETTER = {0: 1, 1: -1, 2: 2, 3: -2}  # (id-6)%4 -> c in  c r c^-1


def apply_ac_block(s: List[List[int]], m: int) -> None:
    if m == 0:
        s[0] = inv(s[0])
    elif m == 1:
        s[1] = inv(s[1])
    elif m == 2:
        s[0] = free_reduce(s[0] + s[1])
    elif m == 3:
        s[0] = free_reduce(s[0] + inv(s[1]))
    elif m == 4:
        s[1] = free_reduce(s[1] + s[0])
    elif m == 5:
        s[1] = free_reduce(s[1] + inv(s[0]))
    elif 6 <= m <= 13:
        i = (m - 6) // 4
        c = _CONJ_LETTER[(m - 6) % 4]
        s[i] = free_reduce([c] + s[i] + [-c])
    else:
        raise ValueError(m)


def _fail(code: str, **kw) -> dict:
    d = {"ok": False, "error": code}
    d.update(kw)
    return d


def replay_ac(initial: Sequence[Sequence[int]], moves: Sequence[int]) -> dict:
    """AC problem: ids 0-13, target exactly [[1],[2]]."""
    if len(moves) > MAX_PATH:
        return _fail("E_PATH_TOO_LONG")
    s = [list(r) for r in initial]
    work = sum(len(r) for r in s)
    for k, m in enumerate(moves):
        if type(m) is not int or not 0 <= m <= 13:
            return _fail("E_BAD_MOVE_ID", move_index=k)
        apply_ac_block(s, m)
        tot = sum(len(r) for r in s)
        if tot > MAX_TOTAL:
            return _fail("E_LENGTH_LIMIT", move_index=k)
        work += tot
        if work > MAX_WORK:
            return _fail("E_WORK_BUDGET", move_index=k)
    if s != [[1], [2]]:
        return _fail("E_NOT_TARGET", final_shape=[len(r) for r in s])
    return {"ok": True, "length": len(moves), "work": work}


def replay_stable(initial: Sequence[Sequence[int]], moves: Sequence[int]) -> dict:
    """Stable AC problem, rank-2 subset of the ids: target is the empty presentation, at most 8 generators."""
    if len(moves) > MAX_PATH:
        return _fail("E_PATH_TOO_LONG")
    s = [list(r) for r in initial]
    work = sum(len(r) for r in s)
    for k, m in enumerate(moves):
        if type(m) is not int or not 0 <= m <= 22:
            return _fail("E_BAD_MOVE_ID", move_index=k, note="replayer supports ids 0-22 only")
        if m <= 13:
            if len(s) < 2:
                return _fail("E_MOVE_NOT_APPLICABLE", move_index=k, reason="relator_out_of_rank")
            apply_ac_block(s, m)
        elif m == 14:
            if len(s) >= 8:
                return _fail("E_MOVE_NOT_APPLICABLE", move_index=k, reason="max_rank_exceeded")
            s.append([len(s) + 1])
        else:
            i = m - 15
            if i >= len(s):
                return _fail("E_MOVE_NOT_APPLICABLE", move_index=k, reason="relator_out_of_rank")
            r = s[i]
            if len(r) != 1 or r[0] <= 0:
                return _fail("E_MOVE_NOT_APPLICABLE", move_index=k, reason="destabilize_precondition")
            g = r[0]
            if any(abs(a) == g for j, o in enumerate(s) if j != i for a in o):
                return _fail("E_MOVE_NOT_APPLICABLE", move_index=k, reason="destabilize_precondition")
            del s[i]
            s = [[a - 1 if a > g else (a + 1 if a < -g else a) for a in o] for o in s]
        tot = sum(len(r) for r in s)
        if tot > MAX_TOTAL:
            return _fail("E_LENGTH_LIMIT", move_index=k)
        work += tot
        if work > MAX_WORK:
            return _fail("E_WORK_BUDGET", move_index=k)
    if s != []:
        return _fail("E_NOT_TARGET", final_shape=[len(r) for r in s])
    return {"ok": True, "length": len(moves), "work": work}


# ------------------------------------------------------------------ endpoint suffixes (README tables)
# final AC state -> shortest published suffix to reach exactly (x, y)
AC_SUFFIX = {
    ((1,), (2,)): [],
    ((1,), (-2,)): [1],
    ((-1,), (2,)): [0],
    ((-1,), (-2,)): [0, 1],
    ((-2,), (1,)): [2, 5, 2, 8],
    ((2,), (-1,)): [3, 4, 3, 10],
    ((-2,), (-1,)): [2, 0, 4, 3],
    ((2,), (1,)): [0, 2, 5, 2, 8],
}


def state_after(initial: Sequence[Sequence[int]], moves: Sequence[int]) -> List[List[int]]:
    s = [list(r) for r in initial]
    for m in moves:
        apply_ac_block(s, m)
    return s


def ac_suffix(state: Sequence[Sequence[int]]) -> Optional[List[int]]:
    return AC_SUFFIX.get(tuple(tuple(r) for r in state))


def stable_suffix(state: Sequence[Sequence[int]]) -> Optional[List[int]]:
    """From a signed permutation of (x, y): invert negative relators, then destabilize relator 1 and 0."""
    if len(state) != 2 or any(len(r) != 1 for r in state) or {abs(r[0]) for r in state} != {1, 2}:
        return None
    suffix = [i for i, r in enumerate(state) if r[0] < 0]   # ids 0/1 invert r0/r1
    return suffix + [16, 15]


# ------------------------------------------------------------------ our text move format -> official ids
_CONJ_BASE = {-1: 0, 1: 1, -2: 2, 2: 3}


def our_moves_to_ids(lines: Sequence[str]) -> List[int]:
    """INV i | MUL i j | MULI i j | CONJ i g   (1-based relator indices, signed generator g)."""
    ids: List[int] = []
    for raw in lines:
        raw = raw.split("#", 1)[0].strip()
        if not raw:
            continue
        t = raw.split()
        op = t[0]
        if op == "INV":
            ids.append(int(t[1]) - 1)
        elif op in ("MUL", "MULI"):
            i, j = int(t[1]) - 1, int(t[2]) - 1
            base = {(0, 1): 2, (1, 0): 4}[(i, j)]
            ids.append(base + (1 if op == "MULI" else 0))
        elif op == "CONJ":
            i, g = int(t[1]) - 1, int(t[2])
            ids.append(6 + 4 * i + _CONJ_BASE[g])
        else:
            raise ValueError("unsupported move in 2-generator AC path: " + raw)
    return ids


if __name__ == "__main__":
    # tiny self-test from the README's own endpoint table
    for fin, suf in AC_SUFFIX.items():
        s = [list(r) for r in fin]
        for m in suf:
            apply_ac_block(s, m)
        assert s == [[1], [2]], (fin, suf, s)
    for sgn1 in (1, -1):
        for sgn2 in (1, -1):
            for perm in ((1, 2), (2, 1)):
                st = [[sgn1 * perm[0]], [sgn2 * perm[1]]]
                suf = stable_suffix(st)
                assert replay_stable(st, suf)["ok"], (st, suf)
    # README example: an AC solution + [16,15] solves the stable problem
    assert replay_stable([[1, 2], [2]], [3, 16, 15])["ok"]            # r0 <- r0 r1^-1 gives (x, y), then destabilize
    assert replay_ac([[1, 2], [2]], [3])["ok"]
    assert not replay_ac([[2], [1]], [])["ok"]                         # (y, x) is not the ordered target
    print("sair_official.py self-test passed")
