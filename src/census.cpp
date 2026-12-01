// census.cpp -- Experiment A: how much does canonicalisation shrink the neighbourhood of AK(3)?
//
// build: g++ -O2 -std=c++17 -o census census.cpp
// usage: census selftest
//        census prim      [--depth D]                  14 official moves on RAW states (no quotient in the search)
//        census gs        [--depth D] [--cap C]        canonical H1 graph, cancelling-junction neighbours (GS)
//        census full      [--depth D] [--cap C]        canonical H1 graph, ALL rotation products (symmetric set)
//        census component [--cap C] [--edges gs|full] [--h3]   size of the bounded component of the start state
//        census audit     [--cap C] [--samples N]      how symmetric is the GS edge relation?
//   common: [--pres file]   start presentation (default: AK(3));  [--ak N] AK(N) instead
//
// Regression targets from the literature (engine-relative, GS graph, H1 canonical form; Carreras 2026):
//   AK(3) side: 1,532,732 states with total length < 25   ->  census component --cap 24
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <unordered_map>
#include <unordered_set>

#include "symmetry.hpp"

using namespace ac;

static uint64_t raw_key(const Presentation& p) {
    uint64_t h = 1469598103934665603ULL;
    for (const Word& w : p.r) {
        for (Letter c : w) { h ^= (uint8_t)c; h *= 1099511628211ULL; }
        h ^= 0xFF; h *= 1099511628211ULL;
    }
    h ^= h >> 33; h *= 0xff51afd7ed558ccdULL; h ^= h >> 33;
    return h;
}

static std::vector<Move> primitive_moves() {
    std::vector<Move> m = {INV(0), INV(1), MUL(0, 1), MULI(0, 1), MUL(1, 0), MULI(1, 0)};
    for (int i = 0; i < 2; ++i) for (int g : {-1, 1, -2, 2}) m.push_back(CONJ(i, g));
    return m;  // = the 14 official ids 0..13
}

static Presentation ak(int n) {
    Presentation p;
    p.n = 2;
    Word r1(n, 1);
    for (int k = 0; k < n + 1; ++k) r1.push_back(-2);
    p.r = {reduce(Word{1, 2, 1, -2, -1, -2}), reduce(r1)};   // same order as ac::ak3()
    return p;
}

struct Layer {
    size_t states = 0, generated = 0, newH1 = 0, newH3 = 0, minTot = SIZE_MAX, maxTot = 0, maxRel = 0;
    void see(const Presentation& q) {
        minTot = std::min(minTot, q.total_length());
        maxTot = std::max(maxTot, q.total_length());
        maxRel = std::max(maxRel, q.max_length());
    }
};

static void header() {
    std::cout << std::setw(5) << "depth" << std::setw(12) << "layer" << std::setw(14) << "cumulative" << std::setw(10)
              << "branch" << std::setw(11) << "gen/state" << std::setw(12) << "new H1" << std::setw(12) << "cum H1"
              << std::setw(12) << "cum H3" << std::setw(8) << "minLen" << std::setw(8) << "maxLen" << std::setw(8)
              << "maxRel" << "\n";
}
static void row(int d, const Layer& L, size_t cum, size_t cumH1, size_t cumH3, double branch, double genPer) {
    std::cout << std::setw(5) << d << std::setw(12) << L.states << std::setw(14) << cum << std::setw(10) << std::fixed
              << std::setprecision(2) << branch << std::setw(11) << genPer << std::setw(12) << L.newH1 << std::setw(12)
              << cumH1 << std::setw(12) << cumH3 << std::setw(8) << L.minTot << std::setw(8) << L.maxTot << std::setw(8)
              << L.maxRel << std::endl;
}

// ------------------------------------------------------------------ primitive census
static void census_prim(const Presentation& root, int depth) {
    const auto moves = primitive_moves();
    std::unordered_set<uint64_t> raw, h1, h3;
    std::vector<Presentation> frontier{root};
    raw.insert(raw_key(root)); h1.insert(key_h1(root)); h3.insert(key_h3(root));
    std::cout << "PRIMITIVE: 14 official moves on raw states (exact dedup); H1/H3 count classes after cyclic reduction\n";
    header();
    Layer L0; L0.states = 1; L0.see(root);
    row(0, L0, 1, 1, 1, 0, 0);
    size_t prev = 1;
    for (int d = 1; d <= depth; ++d) {
        Layer L;
        std::vector<Presentation> next;
        size_t inFrontier = frontier.size();
        for (const Presentation& S : frontier)
            for (const Move& m : moves) {
                Presentation q = S;
                if (apply(q, m)) continue;
                ++L.generated;
                if (!raw.insert(raw_key(q)).second) continue;
                ++L.states;
                L.see(q);
                if (h1.insert(key_h1(q)).second) ++L.newH1;
                if (h3.insert(key_h3(q)).second) ++L.newH3;
                next.push_back(std::move(q));
            }
        row(d, L, raw.size(), h1.size(), h3.size(), (double)L.states / prev, (double)L.generated / inFrontier);
        prev = L.states;
        frontier = std::move(next);
    }
}

// ------------------------------------------------------------------ canonical-graph census
static void census_canon(const Presentation& init, int depth, size_t cap, bool require_cancel, const char* label) {
    std::vector<Move> prefix;
    const Presentation root = make_root(init, prefix);
    std::unordered_set<uint64_t> h1, h3;
    std::vector<Presentation> frontier{root};
    h1.insert(key_h1(root)); h3.insert(key_h3(root));
    std::cout << label << " (canonical H1 states; cap " << cap << ")\n";
    header();
    Layer L0; L0.states = 1; L0.see(root);
    row(0, L0, 1, 1, 1, 0, 0);
    size_t prev = 1;
    for (int d = 1; d <= depth; ++d) {
        Layer L;
        std::vector<Presentation> next;
        size_t inFrontier = frontier.size();
        for (const Presentation& S : frontier)
            for_each_neighbor(S, cap, [&](const Edge&, Presentation& q, uint32_t) {
                ++L.generated;
                if (!h1.insert(key_h1(q)).second) return;
                ++L.states; ++L.newH1;
                L.see(q);
                if (h3.insert(key_h3(q)).second) ++L.newH3;
                next.push_back(std::move(q));
            }, require_cancel);
        row(d, L, h1.size(), h1.size(), h3.size(), (double)L.states / prev, (double)L.generated / inFrontier);
        prev = L.states;
        frontier = std::move(next);
    }
}

// ------------------------------------------------------------------ bounded component (regression)
static void component(const Presentation& init, size_t cap, bool require_cancel, KeyMode mode) {
    std::vector<Move> prefix;
    const Presentation root = make_root(init, prefix);
    if (root.total_length() > cap) { std::cout << "start state longer than cap\n"; return; }
    auto t0 = std::chrono::steady_clock::now();
    std::unordered_set<uint64_t> seen;
    std::vector<Presentation> q;
    q.push_back(root);
    seen.insert(key_mode(root, mode));
    std::map<size_t, size_t> hist;
    hist[root.total_length()]++;
    for (size_t head = 0; head < q.size(); ++head) {
        Presentation S = std::move(q[head]);
        for_each_neighbor(S, cap, [&](const Edge&, Presentation& n, uint32_t) {
            if (!seen.insert(key_mode(n, mode)).second) return;
            hist[n.total_length()]++;
            q.push_back(std::move(n));
        }, require_cancel);
        if ((head & 0x3FFFF) == 0 && head) {
            double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::cerr << "  expanded " << head << " / " << q.size() << " discovered, " << s << "s\n";
        }
    }
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::cout << "component of the start state, total length <= " << cap << ", edges="
              << (require_cancel ? "GS(cancelling)" : "full(all rotation products)") << ", key="
              << (mode == KeyMode::H1 ? "H1" : "H3") << ":\n  states = " << seen.size() << "   time = " << secs << "s\n  by total length:";
    for (auto& kv : hist) std::cout << " " << kv.first << ":" << kv.second;
    std::cout << "\n";
}

// ------------------------------------------------------------------ symmetry audit of the GS edge relation
static void audit(const Presentation& init, size_t cap, size_t samples) {
    std::vector<Move> prefix;
    const Presentation root = make_root(init, prefix);
    std::unordered_set<uint64_t> seen{key_h1(root)};
    std::vector<Presentation> q{root};
    for (size_t head = 0; head < q.size() && q.size() < samples; ++head) {
        Presentation S = q[head];
        for_each_neighbor(S, cap, [&](const Edge&, Presentation& n, uint32_t) {
            if (q.size() < samples && seen.insert(key_h1(n)).second) q.push_back(n);
        });
    }
    size_t gsEdges = 0, gsSym = 0, ncEdges = 0, ncRevGS = 0;
    for (const Presentation& S : q) {
        const uint64_t kS = key_h1(S);
        std::unordered_map<uint64_t, Presentation> gs, full;
        for_each_neighbor(S, cap, [&](const Edge&, Presentation& n, uint32_t) { gs.emplace(key_h1(n), n); }, true);
        for_each_neighbor(S, cap, [&](const Edge&, Presentation& n, uint32_t) { full.emplace(key_h1(n), n); }, false);
        auto reaches = [&](const Presentation& N) {   // does the GS relation lead from N back to S?
            bool hit = false;
            for_each_neighbor(N, std::max(cap, N.total_length()) + 0, [&](const Edge&, Presentation& m, uint32_t) {
                if (!hit && key_h1(m) == kS) hit = true;
            }, true);
            return hit;
        };
        for (auto& kv : gs) {
            if (kv.first == kS) continue;
            ++gsEdges;
            if (reaches(kv.second)) ++gsSym;
        }
        for (auto& kv : full) {
            if (kv.first == kS || gs.count(kv.first)) continue;
            ++ncEdges;
            if (reaches(kv.second)) ++ncRevGS;
        }
    }
    std::cout << "audit over " << q.size() << " states (cap " << cap << "):\n"
              << "  GS edges S->N: " << gsEdges << ", of which N->S is also a GS edge: " << gsSym << " ("
              << std::fixed << std::setprecision(1) << (gsEdges ? 100.0 * gsSym / gsEdges : 0) << "%)\n"
              << "  non-cancelling-only edges S->N: " << ncEdges << ", of which N->S is a GS edge: " << ncRevGS << " ("
              << (ncEdges ? 100.0 * ncRevGS / ncEdges : 0) << "%)\n";
}

// ------------------------------------------------------------------ self-tests
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "CHECK FAILED line " << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (0)

static bool selftest() {
    std::mt19937_64 rng(7);
    const auto moves = primitive_moves();
    const Presentation start = ak(3);
    CHECK(start == ak3());
    // 1) every signed permutation commutes with every primitive move
    for (const SignedPerm& s : signed_perms()) {
        const SignedPerm si = perm_inverse(s);
        CHECK(apply_perm(si, apply_perm(s, start)) == start);
        for (int trial = 0; trial < 50; ++trial) {
            Presentation p = start, pp = apply_perm(s, start);
            for (int step = 0; step < 25; ++step) {
                const Move m = moves[rng() % moves.size()];
                Presentation a = p, b = pp;
                if (apply(a, m)) continue;
                CHECK(apply(b, map_move(s, m)) == nullptr);
                if (a.total_length() > 80) continue;
                p = a; pp = b;
                CHECK(apply_perm(s, p) == pp);
            }
        }
    }
    // 2) key invariances: H1 under conjugation/inversion/relator swap; H3 additionally under signed permutations
    for (int trial = 0; trial < 200; ++trial) {
        Presentation p = start;
        for (int step = 0; step < 20; ++step) {
            Presentation a = p;
            if (apply(a, moves[rng() % moves.size()]) || a.total_length() > 60) continue;
            p = a;
        }
        const uint64_t h1 = key_h1(p), h3 = key_h3(p);
        for (int k = 0; k < 5; ++k) {                         // pure conjugation / inversion moves keep the H1 class
            Presentation c = p;
            apply(c, CONJ((int)(rng() % 2), (rng() & 1) ? 1 + (int)(rng() % 2) : -1 - (int)(rng() % 2)));
            apply(c, INV((int)(rng() % 2)));
            CHECK(key_h1(c) == h1);
        }
        Presentation sw = p;
        std::swap(sw.r[0], sw.r[1]);
        CHECK(key_h1(sw) == h1);
        for (const SignedPerm& s : signed_perms()) CHECK(key_h3(apply_perm(s, p)) == h3);
    }
    // 3) the 8 images of AK(3) collapse to one H3 key, and H1 distinguishes at least two of them
    std::unordered_set<uint64_t> k1, k3;
    for (const SignedPerm& s : signed_perms()) { k1.insert(key_h1(apply_perm(s, start))); k3.insert(key_h3(apply_perm(s, start))); }
    CHECK(k3.size() == 1 && k1.size() >= 2);
    std::cout << "images of AK(3): " << k1.size() << " distinct H1 keys, " << k3.size() << " H3 key\n";
    return true;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << "usage: census selftest|prim|gs|full|component|audit [options]\n"; return 2; }
    const std::string mode = argv[1];
    int depth = 4;
    size_t cap = 40, samples = 300;
    bool full_edges = false, h3 = false;
    Presentation start = ak3();
    for (int a = 2; a < argc; ++a) {
        std::string s = argv[a];
        auto next = [&]() -> std::string { if (a + 1 >= argc) { std::cerr << "missing value for " << s << "\n"; std::exit(2); } return argv[++a]; };
        if (s == "--depth") depth = std::stoi(next());
        else if (s == "--cap") cap = std::stoull(next());
        else if (s == "--samples") samples = std::stoull(next());
        else if (s == "--edges") full_edges = (next() == "full");
        else if (s == "--h3") h3 = true;
        else if (s == "--ak") start = ak(std::stoi(next()));
        else if (s == "--pres") { std::ifstream f(next()); if (!f) { std::cerr << "cannot open file\n"; return 2; } start = read_presentation(f); }
        else { std::cerr << "unknown option " << s << "\n"; return 2; }
    }
    if (mode == "selftest") { bool ok = selftest(); std::cout << (ok ? "selftest passed\n" : "selftest FAILED\n"); return ok ? 0 : 1; }
    if (mode == "prim") census_prim(start, depth);
    else if (mode == "gs") census_canon(start, depth, cap, true, "GS (cancelling-junction products)");
    else if (mode == "full") census_canon(start, depth, cap, false, "FULL (all rotation products)");
    else if (mode == "component") component(start, cap, !full_edges, h3 ? KeyMode::H3 : KeyMode::H1);
    else if (mode == "audit") audit(start, cap, samples);
    else { std::cerr << "unknown mode\n"; return 2; }
    return 0;
}
