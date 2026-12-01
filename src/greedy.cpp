// greedy.cpp -- single-instance CLI around greedy_core.hpp (+ optional path shortening).
// build: g++ -O2 -std=c++17 -o greedy greedy.cpp
// usage: greedy <presentation.txt> [--max-nodes N] [--max-discovered D] [--max-len L] [--time-limit SEC] [--out moves.txt]
//               [--table] [--shorten] [--window W] [--stride S] [--shorten-budget B] [--shorten-time SEC]
#include <fstream>
#include <iostream>

#include "shorten.hpp"

using namespace ac;

int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << "usage: greedy <presentation.txt> [options] (see header comment)\n"; return 2; }
    size_t max_nodes = 2000000, max_discovered = 5000000, max_total = 50, window = 12, stride = 3, sbudget = 4000, slack = 2;
    double tlimit = 1e9, stime = 60;
    std::string out_path;
    bool table = false, shorten = false;
    for (int a = 2; a < argc; ++a) {
        std::string s = argv[a];
        auto next = [&]() -> std::string { if (a + 1 >= argc) { std::cerr << "missing value for " << s << "\n"; std::exit(2); } return argv[++a]; };
        if (s == "--max-nodes") max_nodes = std::stoull(next());
        else if (s == "--max-discovered") max_discovered = std::stoull(next());
        else if (s == "--max-len") max_total = std::stoull(next());
        else if (s == "--time-limit") tlimit = std::stod(next());
        else if (s == "--out") out_path = next();
        else if (s == "--table") table = true;
        else if (s == "--shorten") shorten = true;
        else if (s == "--window") window = std::stoull(next());
        else if (s == "--stride") stride = std::max<size_t>(1, std::stoull(next()));
        else if (s == "--shorten-budget") sbudget = std::stoull(next());
        else if (s == "--shorten-time") stime = std::stod(next());
        else { std::cerr << "unknown option " << s << "\n"; return 2; }
    }
    std::ifstream fp(argv[1]);
    if (!fp) { std::cerr << "cannot open " << argv[1] << "\n"; return 2; }
    const Presentation initial = read_presentation(fp);
    if (initial.n != 2) { std::cerr << "2-generator presentations only\n"; return 2; }

    std::vector<Move> prefix;
    const Presentation root = make_root(initial, prefix);
    SolveResult R = solve_greedy(root, max_nodes, max_total, tlimit, max_discovered);
    std::cout << "expanded: " << R.expanded << "   discovered: " << R.discovered << "   time: " << R.secs << "s\n";
    if (table) {
        std::cout << "first-expanded counts by total length (len:expansions before):";
        for (size_t L = 0; L < R.got.size(); ++L) if (R.got[L]) std::cout << " " << L << ":" << R.first_pop[L];
        std::cout << "\n";
    }
    if (!R.solved) {
        std::cout << "NOT SOLVED within limits (max-nodes " << max_nodes << ", max-len " << max_total
                  << "); largest length discovered: " << R.peak_len_seen << "\n";
        return 1;
    }
    std::vector<Move> moves;
    size_t peak = 0;
    if (!build_moves(initial, root, prefix, R.edges, moves, &peak)) { std::cout << "INTERNAL ERROR: path failed replay\n"; return 3; }
    const size_t greedy_moves = moves.size();
    size_t edges = R.edges.size();

    if (shorten) {
        std::vector<Presentation> S = states_of(root, R.edges);
        size_t cap = root.total_length();
        for (const auto& s : S) cap = std::max(cap, s.total_length());
        ShortenStats st;
        std::vector<Edge> E2 = shorten_edges(root, R.edges, cap + slack, window, sbudget, stride, stime, &st);
        std::vector<Move> moves2;
        size_t peak2 = 0;
        if (build_moves(initial, root, prefix, E2, moves2, &peak2) && moves2.size() < moves.size()) {
            moves = std::move(moves2);
            peak = peak2;
            edges = E2.size();
        }
        std::cout << "shortening: edge-cost " << st.cost_before << " -> " << st.cost_after << " (" << st.splices << " splices)\n";
    }
    std::cout << "SOLVED. search edges: " << edges << "   primitive moves: " << greedy_moves << " -> " << moves.size()
              << "   peak total length on path: " << peak << "\n";
    if (!out_path.empty()) {
        std::ofstream fo(out_path);
        for (const Move& m : moves) fo << str(m) << "\n";
        std::cout << "wrote " << out_path << "\n";
    }
    return 0;
}
