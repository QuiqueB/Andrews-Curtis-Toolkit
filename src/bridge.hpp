// bridge.hpp -- turning a membership hit into a path.
//
// A hit says: forward state S (exact words) lies in the same H1 class as phi(T), T a dataset presentation.
// To get a trivialization of the START presentation we still need
//   (1) bridge   : explicit official moves S -> phi(T) EXACTLY (same ordered pair of freely reduced words),
//   (2) T's path : a path T -> (x,y)  (datasets contain presentations only; we solve T with greedy),
//   (3) mapping  : that path pushed through phi (map_move), giving phi(T) -> phi(x,y), then a short cleanup
//                  to the strict target (x,y).
// The assembled move list is compressed and REPLAYED from the start presentation; nothing is trusted unreplayed.
//
// ALIGNMENT (two presentations A, B in the same H1 class)
//   per relator: B_i = g U g^-1 with U cyclically reduced. If A_i^(+-1) = u v and U = v u, then
//   B_i = c^-1 A_i^(+-1) c  with  c = u g^-1  or  c = v^-1 g^-1.  Conjugating by the letters of c one at a time
//   (CONJ g = g^-1 r g) realises the conjugation by the word c.
//   swap: (a,b) -> (b,a) in 4 multiplications/inversions plus a conjugation by the word a (or b):
//     (a,b) -MUL(0,1)-> (ab,b) -MULI(1,0)-> (ab,a^-1) -MUL(0,1)-> (aba^-1,a^-1) -INV(1)-> (aba^-1,a)
//           -CONJ by the letters of a-> (b,a)
#pragma once
#include "shorten.hpp"
#include "symmetry.hpp"

namespace ac {

inline Word core_of(const Word& w, Word* conj_prefix = nullptr) {
    Word c = w;
    cyc_reduce(c);
    if (conj_prefix) *conj_prefix = Word(w.begin(), w.begin() + (w.size() - c.size()) / 2);
    return c;
}

// moves taking relator `rel` (currently a_in, freely reduced) to exactly b; false if their classes differ
inline bool relator_align(const Word& a_in, const Word& b, int rel, std::vector<Move>& out) {
    std::vector<Move> pre;
    Word a = a_in;
    while (a.size() >= 2 && a.front() == -a.back()) {          // strip a conjugating prefix first
        const Letter g = a.front();
        pre.push_back(CONJ(rel, g));
        a = conjugate(a, g);
    }
    Word g;
    const Word U = core_of(b, &g);
    const Word ginv = inverse(g);
    size_t bestCost = SIZE_MAX;
    int bestFlip = 0;
    Word bestC;
    for (int flip = 0; flip < 2; ++flip) {
        const Word ap = flip ? inverse(a) : a;
        if (ap.size() != U.size()) continue;
        for (size_t k = 0; k < ap.size(); ++k) {
            if (rotl(ap, k) != U) continue;
            const Word u(ap.begin(), ap.begin() + k), v(ap.begin() + k, ap.end());
            for (int opt = 0; opt < 2; ++opt) {
                Word c = opt == 0 ? multiply(u, ginv) : multiply(inverse(v), ginv);
                const size_t cost = flip + c.size();
                if (cost < bestCost) { bestCost = cost; bestFlip = flip; bestC = std::move(c); }
            }
        }
    }
    if (bestCost == SIZE_MAX) return false;
    Word cur = bestFlip ? inverse(a) : a;
    std::vector<Move> mv = pre;
    if (bestFlip) mv.push_back(INV(rel));
    for (Letter l : bestC) { mv.push_back(CONJ(rel, l)); cur = conjugate(cur, l); }
    if (cur != b) return false;                                 // never emit an unverified alignment
    out.insert(out.end(), mv.begin(), mv.end());
    return true;
}

inline std::vector<Move> swap_moves(const Word& a, const Word& b) {
    std::vector<Move> m;
    if (a.size() <= b.size()) {
        m = {MUL(0, 1), MULI(1, 0), MUL(0, 1), INV(1)};
        for (Letter l : a) m.push_back(CONJ(0, l));              // (aba^-1, a) -> (b, a)
    } else {
        m = {MUL(1, 0), MULI(0, 1), MUL(1, 0), INV(0)};          // mirror image
        for (Letter l : b) m.push_back(CONJ(1, l));              // (b, bab^-1) -> (b, a)
    }
    return m;
}

// Exact alignment A -> B (both 2-relator, freely reduced, same H1 class). Appends the cheaper of the
// straight and swapped variants to `out`; the result is replay-checked.
inline bool align_to(const Presentation& A, const Presentation& B, std::vector<Move>& out) {
    if (A.n != 2 || B.n != 2 || A.r.size() != 2 || B.r.size() != 2) return false;
    auto cls = [](const Word& w) { return canon_relator(core_of(w)); };
    const Word ca0 = cls(A.r[0]), ca1 = cls(A.r[1]), cb0 = cls(B.r[0]), cb1 = cls(B.r[1]);
    std::vector<Move> best;
    bool have = false;
    auto consider = [&](std::vector<Move>& cand) {
        Presentation chk = A;
        for (const Move& m : cand) if (apply(chk, m)) return;
        if (!(chk == B)) return;
        if (!have || cand.size() < best.size()) { best = cand; have = true; }
    };
    if (ca0 == cb0 && ca1 == cb1) {
        std::vector<Move> c;
        if (relator_align(A.r[0], B.r[0], 0, c) && relator_align(A.r[1], B.r[1], 1, c)) consider(c);
    }
    if (ca0 == cb1 && ca1 == cb0) {
        std::vector<Move> c = swap_moves(A.r[0], A.r[1]);
        if (relator_align(A.r[1], B.r[0], 0, c) && relator_align(A.r[0], B.r[1], 1, c)) consider(c);
    }
    if (!have) return false;
    out.insert(out.end(), best.begin(), best.end());
    return true;
}

inline std::vector<Move> map_path(const SignedPerm& s, const std::vector<Move>& moves) {
    std::vector<Move> out;
    out.reserve(moves.size());
    for (const Move& m : moves) out.push_back(map_move(s, m));
    return out;
}

struct Completion {
    bool ok = false;
    std::string why;
    size_t bridge = 0, target_path = 0, total = 0;
    std::vector<Move> moves;   // start -> strict (x,y), replay-verified
};

// start: exact initial presentation; fwd/fin: replayed forward path and the exact state it ends in;
// T: raw target presentation; phi_idx: signed permutation with H1(fin) == H1(phi(T)).
inline Completion complete_hit(const Presentation& start, const std::vector<Move>& fwd, const Presentation& fin,
                               const Presentation& T, int phi_idx, size_t solve_nodes, size_t solve_cap,
                               double solve_time, size_t solve_discovered) {
    Completion C;
    if (phi_idx < 0 || phi_idx > 7) { C.why = "no signed permutation relates the hit state to the target"; return C; }
    const SignedPerm& phi = signed_perms()[phi_idx];
    const Presentation Tphi = apply_perm(phi, T);

    std::vector<Move> bridge;
    if (!align_to(fin, Tphi, bridge)) { C.why = "bridge failed (states not in the same class)"; return C; }

    std::vector<Move> prefix;
    const Presentation rootT = make_root(T, prefix);
    const SolveResult R = solve_greedy(rootT, solve_nodes, solve_cap, solve_time, solve_discovered);
    if (!R.solved) { C.why = "target not solved by greedy within the budget"; return C; }
    std::vector<Move> movesT;
    if (!build_moves(T, rootT, prefix, R.edges, movesT)) { C.why = "internal: target path failed replay"; return C; }
    const std::vector<Move> mapped = map_path(phi, movesT);

    std::vector<Move> all = fwd;
    all.insert(all.end(), bridge.begin(), bridge.end());
    all.insert(all.end(), mapped.begin(), mapped.end());
    Presentation cur = start;
    for (const Move& m : all) if (apply(cur, m)) { C.why = "internal: assembled path failed replay"; return C; }
    if (!cleanup_to_target(cur, all)) { C.why = "cleanup to (x,y) failed"; return C; }
    all = compress_adjacent(compress_segments(all));

    Presentation chk = start;
    for (const Move& m : all) if (apply(chk, m)) { C.why = "internal: final path failed replay"; return C; }
    if (!is_target(chk, Target::Strict)) { C.why = "internal: final path does not end at (x,y)"; return C; }
    C.ok = true;
    C.bridge = bridge.size();
    C.target_path = movesT.size();
    C.total = all.size();
    C.moves = std::move(all);
    return C;
}

}  // namespace ac
