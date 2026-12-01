// membership.cpp -- Experiment B (first step) and Experiment C support.
//
// Forward BFS from a start presentation (default AK(3)) over the bounded component (total length <= cap),
// keyed by H1 so that component sizes match the literature. Every NEWLY DISCOVERED state is also keyed by H3 and
// looked up in a multi-target table built from datasets (AC-19 / AC-1M format) and/or SAIR pool files. A hit means
// the state equals phi(T) up to rotation/inversion/order for a dataset presentation T. For each hit we report the
// origin id, the forward path (reconstructed as official primitive moves and REPLAYED from the start), its peak
// lengths, and the signed permutation phi.
//
// build: g++ -O2 -std=c++17 -o membership membership.cpp
// usage: membership selftest
//        membership [--targets TAG=file]... [--pool TAG=file]... [--limit N] [--slots 24]
//                   [--start ak3 | --ak N | --pres file] [--cap C] [--max-depth D] [--edges gs|full]
//                   [--max-hits K] [--stop-first] [--report out.tsv] [--stats-only] [--complete ...]
//
// COMPLETING A HIT (--complete, see bridge.hpp): a hit alone is not a trivialization. With --complete we also
//   (1) build the bridge S -> phi(T) (exact official moves, including relator swaps),
//   (2) solve T itself with greedy under a budget (datasets list presentations only, no paths),
//   (3) map T's path through phi and append the short cleanup to (x,y),
// then replay the whole assembled path from the start presentation. If T cannot be solved within the budget the
// hit is reported as "not completed" with the reason. Options: [--complete] [--complete-max K]
//   [--solve-nodes N] [--solve-cap L] [--solve-time SEC] [--complete-out DIR]
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <unordered_set>

#include <filesystem>

#include "bridge.hpp"
#include "targets.hpp"

using namespace ac;

struct Node { uint32_t parent; Edge e; };
struct Hit { uint32_t node, target; Presentation s; };
struct SearchOpts {
    size_t cap = 24, max_hits = 50;
    bool require_cancel = true, stop_first = false;
    int max_depth = 1000;
};
struct SearchStats { size_t states = 0; double secs = 0; std::map<size_t, size_t> by_len; };

static void run_search(const Presentation& init, const TargetTable& T, const SearchOpts& o, std::vector<Node>& nodes,
                       std::vector<uint8_t>& depth, std::vector<Hit>& hits, SearchStats& st) {
    auto t0 = std::chrono::steady_clock::now();
    std::vector<Move> prefix;
    const Presentation root = make_root(init, prefix);
    nodes.clear(); depth.clear(); hits.clear();
    std::unordered_set<uint64_t> seen;
    std::vector<Presentation> q;
    auto check = [&](uint32_t id, const Presentation& p) {
        auto it = T.index.find(key_h3(p));
        if (it != T.index.end() && hits.size() < o.max_hits) hits.push_back({id, it->second, p});
    };
    q.push_back(root);
    nodes.push_back({UINT32_MAX, Edge{}});
    depth.push_back(0);
    seen.insert(key_h1(root));
    st.by_len[root.total_length()]++;
    check(0, root);
    for (size_t head = 0; head < q.size(); ++head) {
        if (o.stop_first && !hits.empty()) break;
        const uint8_t dh = depth[head];
        if (dh >= o.max_depth) break;                       // BFS order: everything later is at least as deep
        Presentation S = std::move(q[head]);
        for_each_neighbor(S, o.cap, [&](const Edge& e, Presentation& n, uint32_t) {
            if (!seen.insert(key_h1(n)).second) return;
            const uint32_t id = (uint32_t)nodes.size();
            nodes.push_back({(uint32_t)head, e});
            depth.push_back((uint8_t)(dh + 1));
            st.by_len[n.total_length()]++;
            check(id, n);
            q.push_back(std::move(n));
        }, o.require_cancel);
        if ((head & 0x3FFFF) == 0 && head)
            std::cerr << "  expanded " << head << " / " << q.size() << " discovered, hits so far " << hits.size() << "\n";
    }
    st.states = nodes.size();
    st.secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

// forward path root -> node as official primitive moves, compressed and REPLAYED from `init`
static bool reconstruct(const Presentation& init, const std::vector<Node>& nodes, uint32_t id, std::vector<Move>& moves,
                        size_t& peakTot, size_t& peakRel, Presentation& fin) {
    std::vector<Edge> chain;
    for (uint32_t k = id; nodes[k].parent != UINT32_MAX; k = nodes[k].parent) chain.push_back(nodes[k].e);
    std::reverse(chain.begin(), chain.end());
    std::vector<Move> prefix;
    Presentation cur = make_root(init, prefix);
    moves = prefix;
    for (const Edge& e : chain) apply_edge(cur, e, moves);
    moves = compress_adjacent(compress_segments(moves));
    Presentation chk = init;
    peakTot = chk.total_length();
    peakRel = chk.max_length();
    for (const Move& m : moves) {
        if (apply(chk, m)) return false;
        peakTot = std::max(peakTot, chk.total_length());
        peakRel = std::max(peakRel, chk.max_length());
    }
    fin = chk;
    return true;
}

static int find_phi(const Presentation& S, const Presentation& T) {
    const uint64_t kS = key_h1(S);
    int idx = 0;
    for (const SignedPerm& s : signed_perms()) {
        if (key_h1(apply_perm(s, T)) == kS) return idx;
        ++idx;
    }
    return -1;
}

// ------------------------------------------------------------------ self-test
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "CHECK FAILED line " << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (0)

static std::string dataset_line(const Presentation& p, size_t slots = 24) {
    std::vector<int> v(2 * slots, 0);
    for (int r = 0; r < 2; ++r)
        for (size_t k = 0; k < p.r[r].size(); ++k) v[r * slots + k] = p.r[r][k];
    std::string s = "[";
    for (size_t k = 0; k < v.size(); ++k) s += (k ? ", " : "") + std::to_string(v[k]);
    return s + "]";
}

static Presentation scramble(const Presentation& p, std::mt19937_64& rng) {
    Presentation q = apply_perm(signed_perms()[rng() % 8], p);
    for (Word& w : q.r) {
        if (rng() & 1) w = inverse(w);
        w = rotl(w, rng() % w.size());
        if (rng() % 4 == 0) { const Letter g = (Letter)((rng() & 1 ? 1 : -1) * (1 + (int)(rng() % 2))); w = conjugate(w, g); }
    }
    if (rng() & 1) std::swap(q.r[0], q.r[1]);
    return q;
}

static Presentation scramble_same_class(const Presentation& p, std::mt19937_64& rng) {   // no signed permutation
    Presentation q = p;
    for (Word& w : q.r) {
        if (rng() & 1) w = inverse(w);
        w = rotl(w, rng() % w.size());
        for (int k = 0, n = (int)(rng() % 3); k < n; ++k)
            w = conjugate(w, (Letter)((rng() & 1 ? 1 : -1) * (1 + (int)(rng() % 2))));
    }
    if (rng() & 1) std::swap(q.r[0], q.r[1]);
    return q;
}

static Presentation make_ak(int n) {
    Word r1(n, 1);
    for (int k = 0; k < n + 1; ++k) r1.push_back(-2);
    Presentation p; p.n = 2; p.r = {reduce(Word{1, 2, 1, -2, -1, -2}), reduce(r1)};
    return p;
}
static Presentation make_ms(int n) {   // <x,y | x^-1 y^n x y^-(n+1), x = y^-1 x y x^-1>
    Word r1{-1};
    for (int k = 0; k < n; ++k) r1.push_back(2);
    r1.push_back(1);
    for (int k = 0; k < n + 1; ++k) r1.push_back(-2);
    Presentation p; p.n = 2;
    p.r = {reduce(r1), reduce(Word{1, 1, -2, -1, 2})};
    return p;
}

static bool selftest_bridge() {
    std::mt19937_64 rng(4242);
    // ---- alignment: random scrambles of states from AK(3)'s layers (swap, inversion, rotation, conjugation)
    std::vector<Presentation> pool;
    {
        std::vector<Move> pre;
        const Presentation root = make_root(ak3(), pre);
        std::unordered_set<uint64_t> seen{key_h1(root)};
        std::vector<Presentation> cur{root};
        pool.push_back(root);
        for (int d = 1; d <= 2; ++d) {
            std::vector<Presentation> next;
            for (const Presentation& S : cur)
                for_each_neighbor(S, 40, [&](const Edge&, Presentation& n, uint32_t) {
                    if (seen.insert(key_h1(n)).second) { next.push_back(n); pool.push_back(n); }
                });
            cur = std::move(next);
        }
    }
    size_t swaps = 0, total = 0, movesSum = 0;
    for (int trial = 0; trial < 500; ++trial) {
        const Presentation& P = pool[rng() % pool.size()];
        const Presentation B = scramble_same_class(P, rng);
        std::vector<Move> mv;
        CHECK(align_to(P, B, mv));
        Presentation chk = P;
        for (const Move& m : mv) CHECK(apply(chk, m) == nullptr);
        CHECK(chk == B);
        ++total; movesSum += mv.size();
        if (key_h1(B) == key_h1(P) && B.r[0] != P.r[0] && canon_relator(core_of(B.r[0])) != canon_relator(core_of(P.r[0]))) ++swaps;
    }
    {   // different classes must be refused, never "aligned" wrongly
        std::ifstream f("P1.txt");
        if (f) {
            const Presentation other = read_presentation(f);
            std::vector<Move> mv;
            CHECK(!align_to(pool[0], other, mv));
        }
    }
    std::cout << "bridge: " << total << " random alignments replayed exactly (" << swaps << " needed a relator swap), mean "
              << (double)movesSum / total << " moves\n";

    // ---- completion: plant scrambled (signed-permuted) states of the start's own class, search, assemble, replay
    struct Case { const char* name; Presentation p; };
    for (const Case& cs : {Case{"AK(2)", make_ak(2)}, Case{"MS(3,w*)", make_ms(3)}}) {
        std::vector<Move> pre;
        const Presentation root = make_root(cs.p, pre);
        std::vector<std::vector<Presentation>> layers(4);
        std::unordered_set<uint64_t> seen{key_h1(root)};
        layers[0].push_back(root);
        for (int d = 1; d <= 3; ++d)
            for (const Presentation& S : layers[d - 1])
                for_each_neighbor(S, 40, [&](const Edge&, Presentation& n, uint32_t) {
                    if (seen.insert(key_h1(n)).second) layers[d].push_back(n);
                });
        size_t okCount = 0, minTotal = SIZE_MAX, maxTotal = 0;
        for (int round = 0; round < 8; ++round) {
            const std::string dpath = "/tmp/membership_selftest_complete.txt";
            {
                std::ofstream f(dpath);
                for (int k = 0; k < 3; ++k) {
                    const auto& L = layers[1 + rng() % 3];
                    Presentation sc = scramble(L[rng() % L.size()], rng);
                    if (sc.r[0].size() <= 24 && sc.r[1].size() <= 24) f << dataset_line(sc) << "\n";
                }
            }
            TargetTable T;
            load_dataset(T, dpath, "plant");
            CHECK(T.recs.size() >= 1);
            SearchOpts o; o.cap = 40; o.max_depth = 3; o.max_hits = 1; o.stop_first = true;
            std::vector<Node> nodes; std::vector<uint8_t> depth; std::vector<Hit> hits; SearchStats st;
            run_search(cs.p, T, o, nodes, depth, hits, st);
            CHECK(hits.size() == 1);
            std::vector<Move> moves; size_t pt = 0, pr = 0; Presentation fin;
            CHECK(reconstruct(cs.p, nodes, hits[0].node, moves, pt, pr, fin));
            Presentation Tp;
            CHECK(target_presentation(T, hits[0].target, Tp));
            const int phi = find_phi(fin, Tp);
            CHECK(phi >= 0);
            const Completion C = complete_hit(cs.p, moves, fin, Tp, phi, 200000, 50, 30.0, 3000000);
            if (!C.ok) std::cerr << "completion failed for " << cs.name << ": " << C.why << "\n";
            CHECK(C.ok);
            Presentation chk = cs.p;                                    // independent re-replay of the final path
            for (const Move& m : C.moves) CHECK(apply(chk, m) == nullptr);
            CHECK(is_target(chk, Target::Strict));
            ++okCount; minTotal = std::min(minTotal, C.total); maxTotal = std::max(maxTotal, C.total);
        }
        std::cout << "completion on " << cs.name << ": " << okCount << "/8 planted hits assembled into full paths to (x,y), "
                  << "lengths " << minTotal << ".." << maxTotal << " primitive moves, all replay-verified\n";
    }
    return true;
}

static bool selftest() {
    std::mt19937_64 rng(2026);
    const Presentation start = ak3();
    // layers 0..3 of the GS graph from AK(3)
    std::vector<std::vector<Presentation>> layers(4);
    {
        std::vector<Move> pre;
        const Presentation root = make_root(start, pre);
        std::unordered_set<uint64_t> seen{key_h1(root)};
        layers[0].push_back(root);
        for (int d = 1; d <= 3; ++d)
            for (const Presentation& S : layers[d - 1])
                for_each_neighbor(S, 40, [&](const Edge&, Presentation& n, uint32_t) {
                    if (seen.insert(key_h1(n)).second) layers[d].push_back(n);
                });
    }
    // synthetic dataset: scrambled states from every layer (depth known) plus decoys from other classes
    const std::string dpath = "/tmp/membership_selftest_dataset.txt", ppath = "/tmp/membership_selftest_pool.txt";
    std::vector<Presentation> expected;
    std::vector<int> expectedDepth;
    {
        std::ofstream f(dpath);
        f << "[" << "not a presentation line" << "]\n";                       // must be skipped, not crash
        for (int d = 0; d <= 3; ++d)
            for (int k = 0; k < 25; ++k) {
                const Presentation& s = layers[d][rng() % layers[d].size()];
                Presentation sc = scramble(s, rng);
                if (sc.r[0].size() > 24 || sc.r[1].size() > 24) continue;
                f << dataset_line(sc) << "\n";
                expected.push_back(s);
                expectedDepth.push_back(d);
            }
        for (const char* decoy : {"P1.txt", "P2.txt", "P5.txt", "P6.txt"}) {   // other classes
            std::ifstream pf(decoy);
            if (!pf) continue;
            f << dataset_line(read_presentation(pf)) << "\n";
        }
        for (int k = 0; k < 200; ++k) {                                         // random garbage
            Word a, b;
            for (int j = 0; j < 8 + (int)(rng() % 8); ++j) a.push_back((Letter)((rng() & 1 ? 1 : -1) * (1 + (int)(rng() % 2))));
            for (int j = 0; j < 8 + (int)(rng() % 8); ++j) b.push_back((Letter)((rng() & 1 ? 1 : -1) * (1 + (int)(rng() % 2))));
            Presentation g;
            g.n = 2;
            g.r = {reduce(a), reduce(b)};
            if (g.r[0].empty() || g.r[1].empty()) continue;
            f << dataset_line(g) << "\n";
        }
    }
    {   // pool-style file with AK(3) in disguise
        std::ofstream f(ppath);
        for (int k = 0; k < 5; ++k) {
            const Presentation sc = scramble(start, rng);
            f << "disguise-" << k << ": ";
            for (Letter a : sc.r[0]) f << (int)a << " ";
            f << "| ";
            for (Letter a : sc.r[1]) f << (int)a << " ";
            f << "\n";
        }
        f << "other-0: 1 1 2 2 | 1 2\n";
    }
    TargetTable T;
    load_dataset(T, dpath, "synth");
    load_pool(T, ppath, "pool");
    CHECK(T.bad >= 1);                                                      // the bogus line was rejected
    std::cout << "targets: " << T.recs.size() << " classes from " << T.lines << " lines (" << T.bad << " rejected)\n";

    SearchOpts o;
    o.cap = 40; o.max_depth = 3; o.max_hits = 1000000;
    std::vector<Node> nodes; std::vector<uint8_t> depth; std::vector<Hit> hits; SearchStats st;
    run_search(start, T, o, nodes, depth, hits, st);
    std::cout << "searched " << st.states << " states to depth 3, " << hits.size() << " hits\n";

    std::unordered_set<uint32_t> hitTargets;
    for (const Hit& h : hits) hitTargets.insert(h.target);
    for (size_t i = 0; i < expected.size(); ++i) {                           // every planted target is found
        auto it = T.index.find(key_h3(expected[i]));
        CHECK(it != T.index.end());
        CHECK(hitTargets.count(it->second));
    }
    {   // the start state itself is a target (depth 0); the 5 disguised pool entries fall into the same class,
        // so they are counted as duplicates of that record rather than as separate classes
        bool rootHit = false;
        for (const Hit& h : hits)
            if (h.node == 0) { rootHit = true; CHECK(T.dups[h.target] >= 5); }
        CHECK(rootHit);
    }
    for (const Hit& h : hits) {                                              // no decoy is hit
        const std::string lab = target_label(T, h.target);
        CHECK(lab.rfind("other-", 0) != 0);
        Presentation Tp;
        CHECK(target_presentation(T, h.target, Tp));
        // path replays, ends in the hit state's class, and phi exists
        std::vector<Move> moves; size_t pt = 0, pr = 0; Presentation fin;
        CHECK(reconstruct(start, nodes, h.node, moves, pt, pr, fin));
        CHECK(key_h1(fin) == key_h1(h.s));
        CHECK(find_phi(h.s, Tp) >= 0);
        CHECK(depth[h.node] <= 3);
    }
    std::cout << "every planted target found (depths 0-3), disguised pool entries counted in the root class, decoys silent, "
                 "all hit paths replayed\n";
    return selftest_bridge();
}

int main(int argc, char** argv) {
    if (argc >= 2 && std::string(argv[1]) == "selftest") { bool ok = selftest(); std::cout << (ok ? "selftest passed\n" : "selftest FAILED\n"); return ok ? 0 : 1; }
    TargetTable T;
    SearchOpts o;
    Presentation start = ak3();
    size_t limit = 0, slots = 0, complete_max = 5, solve_nodes = 200000, solve_cap = 50, solve_disc = 3000000;
    double solve_time = 60;
    bool complete = false, stats_only = false;
    std::string report, complete_out;
    std::vector<std::pair<std::string, std::string>> datasets, pools;
    auto split = [](const std::string& s) { auto e = s.find('='); return e == std::string::npos ? std::make_pair(std::string("t"), s) : std::make_pair(s.substr(0, e), s.substr(e + 1)); };
    for (int a = 1; a < argc; ++a) {
        std::string s = argv[a];
        auto next = [&]() -> std::string { if (a + 1 >= argc) { std::cerr << "missing value for " << s << "\n"; std::exit(2); } return argv[++a]; };
        if (s == "--targets") datasets.push_back(split(next()));
        else if (s == "--pool") pools.push_back(split(next()));
        else if (s == "--limit") limit = std::stoull(next());
        else if (s == "--slots") slots = std::stoull(next());
        else if (s == "--cap") o.cap = std::stoull(next());
        else if (s == "--max-depth") o.max_depth = std::stoi(next());
        else if (s == "--edges") o.require_cancel = (next() != "full");
        else if (s == "--max-hits") o.max_hits = std::stoull(next());
        else if (s == "--stop-first") o.stop_first = true;
        else if (s == "--report") report = next();
        else if (s == "--complete") complete = true;
        else if (s == "--stats-only") stats_only = true;
        else if (s == "--complete-max") complete_max = std::stoull(next());
        else if (s == "--solve-nodes") solve_nodes = std::stoull(next());
        else if (s == "--solve-cap") solve_cap = std::stoull(next());
        else if (s == "--solve-time") solve_time = std::stod(next());
        else if (s == "--complete-out") complete_out = next();
        else if (s == "--start") { std::string w = next(); if (w != "ak3") { std::cerr << "--start accepts only ak3 (use --ak N or --pres)\n"; return 2; } }
        else if (s == "--ak") { int n = std::stoi(next()); Word r1(n, 1); for (int k = 0; k < n + 1; ++k) r1.push_back(-2); start.r = {reduce(Word{1, 2, 1, -2, -1, -2}), reduce(r1)}; }
        else if (s == "--pres") { std::ifstream f(next()); if (!f) { std::cerr << "cannot open start file\n"; return 2; } start = read_presentation(f); }
        else { std::cerr << "unknown option " << s << "\n"; return 2; }
    }
    if (datasets.empty() && pools.empty()) { std::cerr << "give at least one --targets TAG=file or --pool TAG=file (or run: membership selftest)\n"; return 2; }

    auto t0 = std::chrono::steady_clock::now();
    try {
        for (auto& d : datasets) load_dataset(T, d.second, d.first, limit, slots);
        for (auto& p : pools) load_pool(T, p.second, p.first);
    } catch (const std::exception& e) { std::cerr << e.what() << "\n"; return 2; }
    double lt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::map<size_t, size_t> tl;
    size_t inRange = 0;
    for (const TargetRec& r : T.recs) { tl[r.total]++; if (r.total <= o.cap) ++inRange; }
    std::cout << "targets: " << T.lines << " lines read, " << T.recs.size() << " distinct H3 classes (" << T.duplicates
              << " duplicate lines, " << T.bad << " rejected), loaded in " << std::fixed << std::setprecision(1) << lt << "s\n"
              << "  classes with total length <= cap " << o.cap << " (the only ones this search can hit): " << inRange << "\n";
    {
        std::vector<size_t> perSrc(T.sources.size(), 0), perSrcIn(T.sources.size(), 0);
        for (const TargetRec& r : T.recs) { perSrc[r.src]++; if (r.total <= o.cap) perSrcIn[r.src]++; }
        for (size_t k = 0; k < T.sources.size(); ++k)
            std::cout << "  source " << T.sources[k].tag << ": " << perSrc[k] << " classes first seen in this source, "
                      << perSrcIn[k] << " of them with total length <= cap\n";
        std::cout << "  target classes by total length:";
        for (auto& kv : tl) std::cout << " " << kv.first << ":" << kv.second;
        std::cout << "\n";
    }
    if (stats_only) return 0;

    std::vector<Node> nodes; std::vector<uint8_t> depth; std::vector<Hit> hits; SearchStats st;
    run_search(start, T, o, nodes, depth, hits, st);
    std::cout << "search: " << st.states << " states in the component (cap " << o.cap << "), " << st.secs << "s\n  by total length:";
    for (auto& kv : st.by_len) std::cout << " " << kv.first << ":" << kv.second;
    std::cout << "\nhits: " << hits.size() << (hits.size() >= o.max_hits ? " (limit reached)" : "") << "\n";

    std::ofstream rep;
    if (!report.empty()) {
        rep.open(report);
        rep << "target\tdepth_edges\tprimitive_moves\tpeak_total_len\tpeak_relator_len\tphi\tstate\ttarget_state\tduplicates\n";
    }
    std::unordered_set<uint32_t> attempted;
    size_t completed = 0;
    for (const Hit& h : hits) {
        std::vector<Move> moves; size_t pt = 0, pr = 0; Presentation fin;
        const bool ok = reconstruct(start, nodes, h.node, moves, pt, pr, fin) && key_h1(fin) == key_h1(h.s);
        Presentation Tp;
        const bool haveT = target_presentation(T, h.target, Tp);
        const int phi = haveT ? find_phi(h.s, Tp) : -1;
        std::cout << "  " << target_label(T, h.target) << "  depth " << (int)depth[h.node] << "  primitive moves " << moves.size()
                  << "  peak total/relator " << pt << "/" << pr << "  phi#" << phi << "  state [" << str(h.s) << "]"
                  << (ok ? "" : "  (PATH REPLAY FAILED)") << "\n";
        if (complete && ok && haveT && attempted.size() < complete_max && attempted.insert(h.target).second) {
            const Completion C = complete_hit(start, moves, fin, Tp, phi, solve_nodes, solve_cap, solve_time, solve_disc);
            if (C.ok) {
                ++completed;
                std::cout << "    COMPLETE: forward " << moves.size() << " + bridge " << C.bridge << " + target path " << C.target_path
                          << " -> " << C.total << " primitive moves, replay-verified from the start\n";
                if (!complete_out.empty()) {
                    std::filesystem::create_directories(complete_out);
                    std::string lab = target_label(T, h.target);
                    for (char& ch : lab) if (ch == ':' || ch == '/' || ch == ' ') ch = '_';
                    std::ofstream f(std::filesystem::path(complete_out) / (lab + ".moves"));
                    for (const Move& m : C.moves) f << str(m) << "\n";
                }
            } else {
                std::cout << "    not completed: " << C.why << "\n";
            }
        }
        if (rep.is_open())
            rep << target_label(T, h.target) << "\t" << (int)depth[h.node] << "\t" << moves.size() << "\t" << pt << "\t" << pr
                << "\t" << phi << "\t" << str(h.s) << "\t" << (haveT ? str(Tp) : "?") << "\t" << T.dups[h.target] << "\n";
    }
    if (complete) std::cout << "completed " << completed << " of " << attempted.size() << " attempted targets\n";
    if (hits.empty())
        std::cout << "no dataset class lies in the component of the start state up to total length " << o.cap
                  << " (under the cancelling-junction edge set).\n";
    return 0;
}