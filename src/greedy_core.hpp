// greedy_core.hpp -- greedy substitution search for 2-generator balanced presentations.
//
//  state    = pair of cyclically reduced relators, identified up to rotation / inversion / order
//  neighbor = substitution move r_i <- rotl(r_i,a) * rotl(r_j^{+-1},b), kept only if the words
//             cancel at the junction (Fagan Sec. 2.3.1; Shehper et al.)
//  Official moves multiply by r_j or r_j^-1 in ONE move, so an "inverse" edge costs no INV.
//  Convention: for inv edges the relator r_j ends as rotl(r_j, c), c = (|r_j| - b) mod |r_j|
//  (same canonical state as before, different representative).
//  priority = total relator length (ties: fewer search steps)
// Every search edge also has an exact PRIMITIVE cost (INV/CONJ/MUL count) and can be expanded
// into primitive AC moves with the engine in ac_engine.hpp.
#pragma once
#include <algorithm>
#include <chrono>
#include <functional>
#include <queue>
#include <unordered_map>
#include <unordered_set>

#include "ac_engine.hpp"

namespace ac {

// ------------------------------------------------------------------ canonical forms
inline Word rotl(const Word& w, size_t a) {  // move the first a letters to the end
    Word out(w.size());
    std::rotate_copy(w.begin(), w.begin() + a, w.end(), out.begin());
    return out;
}

inline size_t least_rotation(const Word& s) {  // O(n) minimal rotation (two pointers)
    size_t n = s.size();
    if (n < 2) return 0;
    size_t i = 0, j = 1, k = 0;
    while (i < n && j < n && k < n) {
        Letter a = s[(i + k) % n], b = s[(j + k) % n];
        if (a == b) { ++k; continue; }
        if (a > b) i += k + 1; else j += k + 1;
        if (i == j) ++j;
        k = 0;
    }
    return std::min(i, j);
}

inline Word canon_relator(const Word& w) {
    Word a = rotl(w, least_rotation(w));
    Word wi = inverse(w);
    Word b = rotl(wi, least_rotation(wi));
    return (b < a) ? b : a;
}

inline uint64_t pair_key(const Word& r0, const Word& r1) {
    Word a = canon_relator(r0), b = canon_relator(r1);
    if (a.size() > b.size() || (a.size() == b.size() && a > b)) std::swap(a, b);
    uint64_t h = 1469598103934665603ULL;
    auto mix = [&](uint8_t c) { h ^= c; h *= 1099511628211ULL; };
    for (Letter c : a) mix((uint8_t)c);
    mix(0);
    for (Letter c : b) mix((uint8_t)c);
    mix(0);
    h ^= h >> 33; h *= 0xff51afd7ed558ccdULL; h ^= h >> 33;
    return h;
}
inline uint64_t key_of(const Presentation& p) { return pair_key(p.r[0], p.r[1]); }

inline void cyc_reduce(Word& w) {  // strip g ... g^-1 ends
    size_t lo = 0, hi = w.size();
    while (hi - lo >= 2 && w[lo] == -w[hi - 1]) { ++lo; --hi; }
    if (lo) w = Word(w.begin() + lo, w.begin() + hi);
}

// ------------------------------------------------------------------ edges
struct Edge { uint8_t i = 0, inv = 0, a = 0, b = 0; };  // r_i <- rotl(r_i,a) * rotl(r_j^{+-1}, b)

// Neighbors of p: f(edge, new presentation, primitive cost).
// require_cancel = true  -> only products whose junction cancels (the "GS" substitution graph, default)
// require_cancel = false -> every rotation-product r_i <- rotl(r_i,a) * rotl(r_j^{+-1},b) (symmetric set)
template <class F>
inline void for_each_neighbor(const Presentation& p, size_t max_total, F&& f, bool require_cancel = true) {
    for (int i = 0; i < 2; ++i) {
        const int j = 1 - i;
        const Word& ri = p.r[i];
        for (int inv = 0; inv < 2; ++inv) {
            const Word cj = inv ? inverse(p.r[j]) : p.r[j];
            for (size_t a = 0; a < ri.size(); ++a) {
                const Letter lastA = ri[(a + ri.size() - 1) % ri.size()];
                for (size_t b = 0; b < cj.size(); ++b) {
                    if (require_cancel && lastA != -cj[b]) continue;
                    Word P = multiply(rotl(ri, a), rotl(cj, b));
                    const size_t before = P.size();
                    cyc_reduce(P);
                    if (P.empty()) continue;
                    Word B = rotl(cj, b);
                    if (P.size() + B.size() > max_total) continue;
                    const uint32_t cost = (uint32_t)(std::min(a, ri.size() - a) + std::min(b, cj.size() - b) +
                                                     1 + (before - P.size()) / 2);
                    Presentation q;
                    q.n = 2;
                    q.r.resize(2);
                    q.r[i] = std::move(P);
                    q.r[j] = inv ? inverse(B) : std::move(B);
                    f(Edge{(uint8_t)i, (uint8_t)inv, (uint8_t)a, (uint8_t)b}, q, cost);
                }
            }
        }
    }
}

// the presentation an edge leads to (direct computation, no primitive moves)
inline Presentation edge_result(const Presentation& p, const Edge& e) {
    const int i = e.i, j = 1 - e.i;
    const Word cj = e.inv ? inverse(p.r[j]) : p.r[j];
    Word B = rotl(cj, e.b);
    Word P = multiply(rotl(p.r[i], e.a), B);
    cyc_reduce(P);
    Presentation q;
    q.n = 2;
    q.r.resize(2);
    q.r[i] = std::move(P);
    q.r[j] = e.inv ? inverse(B) : std::move(B);
    return q;
}

// primitive moves this edge costs from p (rotations + optional INV + MUL + cyclic reductions)
inline uint32_t edge_cost(const Presentation& p, const Edge& e) {
    const int i = e.i, j = 1 - e.i;
    const Word cj = e.inv ? inverse(p.r[j]) : p.r[j];
    Word P = multiply(rotl(p.r[i], e.a), rotl(cj, e.b));
    const size_t before = P.size();
    cyc_reduce(P);
    return (uint32_t)(std::min<size_t>(e.a, p.r[i].size() - e.a) +
                      std::min<size_t>(e.b, cj.size() - e.b) + 1 + (before - P.size()) / 2);
}

// expand an edge into primitive moves, applying them to p (throws on an engine error)
inline void apply_edge(Presentation& p, const Edge& e, std::vector<Move>& out) {
    const int i = e.i, j = 1 - e.i;
    auto step = [&](const Move& m) {
        if (const char* err = apply(p, m)) throw std::runtime_error(std::string("replay: ") + err);
        out.push_back(m);
    };
    auto rotate = [&](int rel, size_t a) {
        const size_t len = p.r[rel].size();
        if (a <= len - a) for (size_t k = 0; k < a; ++k) step(CONJ(rel, p.r[rel].front()));
        else              for (size_t k = 0; k < len - a; ++k) step(CONJ(rel, -p.r[rel].back()));
    };
    const size_t lj = p.r[j].size();
    rotate(j, e.inv ? (lj - e.b % lj) % lj : e.b);  // rotation applied to r_j itself
    rotate(i, e.a);
    step(e.inv ? MULI(i, j) : MUL(i, j));
    while (p.r[i].size() >= 2 && p.r[i].front() == -p.r[i].back()) step(CONJ(i, p.r[i].front()));
}

// ------------------------------------------------------------------ target handling and compression
inline bool is_done(const Presentation& p) {  // both relators single letters, different generators
    return p.r[0].size() == 1 && p.r[1].size() == 1 && std::abs(p.r[0][0]) != std::abs(p.r[1][0]);
}

// (+-x, +-y) in any order -> exactly (x, y) by a tiny BFS over short words
inline bool cleanup_to_target(const Presentation& start, std::vector<Move>& out) {
    if (is_target(start, Target::Strict)) return true;
    struct Node { Presentation p; int parent; Move m; };
    std::vector<Node> q;
    q.push_back({start, -1, Move{}});
    std::unordered_set<std::string> seen{str(start)};
    std::vector<Move> cand = {INV(0), INV(1), MUL(0, 1), MUL(1, 0), MULI(0, 1), MULI(1, 0)};
    for (int r = 0; r < 2; ++r) for (int g : {1, -1, 2, -2}) cand.push_back(CONJ(r, g));
    for (size_t h = 0; h < q.size(); ++h) {
        const Presentation cur = q[h].p;
        for (const Move& m : cand) {
            Presentation nx = cur;
            if (apply(nx, m)) continue;
            if (nx.max_length() > 4) continue;
            if (!seen.insert(str(nx)).second) continue;
            q.push_back({nx, (int)h, m});
            if (is_target(nx, Target::Strict)) {
                std::vector<Move> rev;
                for (int idx = (int)q.size() - 1; q[idx].parent != -1; idx = q[idx].parent) rev.push_back(q[idx].m);
                out.insert(out.end(), rev.rbegin(), rev.rend());
                return true;
            }
        }
    }
    return false;
}

// Between two MUL moves, INV/CONJ moves on a relator act independently of the other relator and
// their net effect is r -> u^-1 r^(+-1) u; rebuild each run as (INV?) + CONJs of reduced u.
inline std::vector<Move> compress_segments(const std::vector<Move>& in) {
    std::vector<Move> out;
    int flip[2] = {0, 0};
    Word u[2];
    auto flush = [&]() {
        for (int r = 0; r < 2; ++r) {
            if (flip[r]) out.push_back(INV(r));
            for (Letter g : u[r]) out.push_back(CONJ(r, g));
            flip[r] = 0;
            u[r].clear();
        }
    };
    for (const Move& m : in) {
        if (m.t == MoveType::INV && m.i < 2) flip[m.i] ^= 1;
        else if (m.t == MoveType::CONJ && m.i < 2) push_reduced(u[m.i], m.g);
        else { flush(); out.push_back(m); }
    }
    flush();
    return out;
}

inline std::vector<Move> compress_adjacent(const std::vector<Move>& in) {
    std::vector<Move> st;
    for (const Move& m : in) {
        if (!st.empty()) {
            const Move& t = st.back();
            bool cancel = (m.t == MoveType::INV && t.t == MoveType::INV && m.i == t.i) ||
                          (m.t == MoveType::CONJ && t.t == MoveType::CONJ && m.i == t.i && m.g == -t.g);
            if (cancel) { st.pop_back(); continue; }
        }
        st.push_back(m);
    }
    return st;
}

// root = initial with both relators cyclically reduced (conjugations recorded in prefix)
inline Presentation make_root(const Presentation& initial, std::vector<Move>& prefix) {
    Presentation root = initial;
    for (int r = 0; r < 2; ++r)
        while (root.r[r].size() >= 2 && root.r[r].front() == -root.r[r].back()) {
            Move m = CONJ(r, root.r[r].front());
            apply(root, m);
            prefix.push_back(m);
        }
    return root;
}

// full primitive path: prefix + edges + cleanup, compressed, then REPLAYED from `initial`.
// Returns false if anything fails to reach the strict target.
inline bool build_moves(const Presentation& initial, const Presentation& root, const std::vector<Move>& prefix,
                        const std::vector<Edge>& edges, std::vector<Move>& moves, size_t* peak = nullptr) {
    Presentation cur = root;
    moves = prefix;
    for (const Edge& e : edges) apply_edge(cur, e, moves);
    if (!cleanup_to_target(cur, moves)) return false;
    moves = compress_adjacent(compress_segments(moves));
    Presentation chk = initial;
    size_t pk = chk.total_length();
    for (const Move& m : moves) {
        if (apply(chk, m)) return false;
        pk = std::max(pk, chk.total_length());
    }
    if (peak) *peak = pk;
    return is_target(chk, Target::Strict);
}

// path up to the "done" state only (both relators single letters), no AC cleanup: used for the
// Stable AC finish, where a signed permutation is reached cheaper than the strict (x, y).
inline bool build_core_moves(const Presentation& initial, const Presentation& root, const std::vector<Move>& prefix,
                             const std::vector<Edge>& edges, std::vector<Move>& moves) {
    Presentation cur = root;
    moves = prefix;
    for (const Edge& e : edges) apply_edge(cur, e, moves);
    moves = compress_adjacent(compress_segments(moves));
    Presentation chk = initial;
    for (const Move& m : moves)
        if (apply(chk, m)) return false;
    return is_done(chk);
}

// ------------------------------------------------------------------ the greedy solver
struct SolveResult {
    bool solved = false;
    std::vector<Edge> edges;  // root -> done state
    size_t expanded = 0, discovered = 0, peak_len_seen = 0;
    double secs = 0;
    std::vector<uint64_t> first_pop;  // first_pop[L] = expansions before the first length-L state
    std::vector<bool> got;
};

inline SolveResult solve_greedy(const Presentation& root, size_t max_nodes, size_t max_total, double time_limit,
                                size_t max_discovered = SIZE_MAX) {
    struct NodeRec { uint32_t parent; Edge e; uint16_t len; };
    struct Entry { uint16_t len; uint32_t depth; uint32_t id; Presentation p; };
    struct Cmp {
        bool operator()(const Entry& a, const Entry& b) const {
            if (a.len != b.len) return a.len > b.len;
            return a.depth > b.depth;
        }
    };
    struct Cand { uint32_t cost; Edge e; Presentation q; };

    SolveResult R;
    auto t0 = std::chrono::steady_clock::now();
    auto elapsed = [&]() { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };

    std::vector<NodeRec> nodes;
    nodes.push_back({UINT32_MAX, Edge{}, (uint16_t)root.total_length()});
    std::unordered_set<uint64_t> seen;
    seen.insert(key_of(root));
    std::priority_queue<Entry, std::vector<Entry>, Cmp> pq;
    pq.push({(uint16_t)root.total_length(), 0, 0, root});
    const size_t tab = std::max(max_total, root.total_length()) + 2;
    R.first_pop.assign(tab, 0);
    R.got.assign(tab, false);
    R.peak_len_seen = root.total_length();
    int64_t found = is_done(root) ? 0 : -1;

    while (found < 0 && !pq.empty() && R.expanded < max_nodes && nodes.size() < max_discovered) {
        if ((R.expanded & 255) == 0 && elapsed() > time_limit) break;
        Entry cur = std::move(const_cast<Entry&>(pq.top()));
        pq.pop();
        ++R.expanded;
        if (!R.got[cur.len]) { R.got[cur.len] = true; R.first_pop[cur.len] = R.expanded; }
        std::vector<Cand> cands;
        for_each_neighbor(cur.p, max_total, [&](const Edge& e, Presentation& q, uint32_t cost) {
            cands.push_back({cost, e, std::move(q)});
        });
        std::stable_sort(cands.begin(), cands.end(), [](const Cand& x, const Cand& y) { return x.cost < y.cost; });
        for (Cand& c : cands) {  // cheapest derivation of each neighbor state is inserted first
            if (!seen.insert(key_of(c.q)).second) continue;
            uint16_t len = (uint16_t)c.q.total_length();
            R.peak_len_seen = std::max<size_t>(R.peak_len_seen, len);
            uint32_t id = (uint32_t)nodes.size();
            nodes.push_back({cur.id, c.e, len});
            if (is_done(c.q)) { found = id; break; }
            pq.push({len, cur.depth + 1, id, std::move(c.q)});
        }
    }
    R.secs = elapsed();
    R.discovered = nodes.size();
    if (found >= 0) {
        R.solved = true;
        for (uint32_t id = (uint32_t)found; nodes[id].parent != UINT32_MAX; id = nodes[id].parent)
            R.edges.push_back(nodes[id].e);
        std::reverse(R.edges.begin(), R.edges.end());
    }
    return R;
}

}  // namespace ac
