// symmetry.hpp -- the 8 signed permutations of (x, y) and canonical keys that quotient by them.
//
// WHY THIS IS SOUND (for the question "is P AC-trivial?"):
//   A signed permutation phi sends each generator to a generator or its inverse. Applying phi to both
//   relators turns every AC move into an AC move (INV and MUL/MULI are unchanged; CONJ by g becomes
//   CONJ by phi(g)), so phi maps AC-classes bijectively onto AC-classes. It maps the trivial presentation
//   to a signed permutation of it, which is AC-trivial (inversions + the 6-move swap). Hence
//   P is AC-trivial  <=>  phi(P) is AC-trivial, and the forward frontier of phi(P) is phi(frontier of P).
//   The eight frontiers carry no extra information: quotienting by all eight (key H3) searches them at once.
//   NOTE: phi(P) need NOT lie in the same AC-class as P (only the trivial class is invariant); a path
//   found for phi(P) is mapped back to P with map_move(phi^-1, .) plus the endpoint suffix.
//
// KEYS
//   H1 : relators cyclically reduced, each canonicalised under rotation + inversion, pair unordered
//        (the canonical form used by Fagan et al. and by Carreras)
//   H3 : minimum of the H1 key over the 8 signed permutations
#pragma once
#include <array>

#include "greedy_core.hpp"

namespace ac {

struct SignedPerm { int8_t x, y; };  // images of generator 1 and 2, as signed letters

inline const std::array<SignedPerm, 8>& signed_perms() {
    static const std::array<SignedPerm, 8> P = {{{1, 2}, {-1, 2}, {1, -2}, {-1, -2},
                                                 {2, 1}, {-2, 1}, {2, -1}, {-2, -1}}};
    return P;
}

inline Letter perm_letter(const SignedPerm& s, Letter a) {
    const Letter im = (std::abs(a) == 1) ? (Letter)s.x : (Letter)s.y;
    return a > 0 ? im : (Letter)-im;
}

inline Word apply_perm(const SignedPerm& s, const Word& w) {
    Word o(w.size());
    for (size_t k = 0; k < w.size(); ++k) o[k] = perm_letter(s, w[k]);
    return o;
}

inline Presentation apply_perm(const SignedPerm& s, const Presentation& p) {
    Presentation q;
    q.n = p.n;
    for (const Word& r : p.r) q.r.push_back(apply_perm(s, r));
    return q;
}

inline SignedPerm perm_inverse(const SignedPerm& s) {
    for (const SignedPerm& t : signed_perms()) {
        if (perm_letter(t, perm_letter(s, 1)) == 1 && perm_letter(t, perm_letter(s, 2)) == 2) return t;
    }
    return SignedPerm{1, 2};
}

// the move phi(m): same relator indices, conjugating letter relabelled
inline Move map_move(const SignedPerm& s, const Move& m) {
    Move o = m;
    if (m.t == MoveType::CONJ) o.g = perm_letter(s, m.g);
    return o;
}

// ---- keys. Raw states from primitive moves are not cyclically reduced, so reduce first.
inline uint64_t key_h1(const Presentation& p) {
    Word a = p.r[0], b = p.r[1];
    cyc_reduce(a);
    cyc_reduce(b);
    return pair_key(a, b);
}

inline uint64_t key_h3(const Presentation& p) {
    Word a = p.r[0], b = p.r[1];
    cyc_reduce(a);
    cyc_reduce(b);
    uint64_t best = UINT64_MAX;
    for (const SignedPerm& s : signed_perms()) best = std::min(best, pair_key(apply_perm(s, a), apply_perm(s, b)));
    return best;
}

enum class KeyMode { H1, H3 };
inline uint64_t key_mode(const Presentation& p, KeyMode m) { return m == KeyMode::H1 ? key_h1(p) : key_h3(p); }

}  // namespace ac
