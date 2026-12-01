// bidir_raw.cpp -- CLI around bidir_raw.hpp.
//
// build: g++ -O2 -std=c++17 -o bidir_raw bidir_raw.cpp
// usage: bidir_raw [--ac00399 | --pres file] [--max-len L] [--max-nodes N] [--max-depth D] [--out moves.txt]
//   default start: ac-00399.  Goal is always the strict trivial presentation <x,y | x,y>.
//   --out writes the path in the ac_check move format; the official ids are printed too.
//
// Expected behaviour: finds SHORT paths exactly (ground truth for calibration) and reports "node limit reached"
// on hard instances such as ac-00399 -- see the note in bidir_raw.hpp.
#include <chrono>
#include <fstream>
#include <iostream>

#include "bidir_raw.hpp"

using namespace ac;

int main(int argc, char** argv) {
    Presentation start = ac00399();
    BiSearchOptions o;
    std::string out;
    for (int a = 1; a < argc; ++a) {
        std::string s = argv[a];
        auto next = [&]() -> std::string { if (a + 1 >= argc) { std::cerr << "missing value for " << s << "\n"; std::exit(2); } return argv[++a]; };
        if (s == "--ac00399") start = ac00399();
        else if (s == "--pres") { std::ifstream f(next()); if (!f) { std::cerr << "cannot open start file\n"; return 2; } start = read_presentation(f); }
        else if (s == "--max-len") o.max_total_length = std::stoull(next());
        else if (s == "--max-nodes") o.max_nodes_per_side = std::stoull(next());
        else if (s == "--max-depth") o.max_depth_per_side = std::stoi(next());
        else if (s == "--out") out = next();
        else { std::cerr << "unknown option " << s << "\n"; return 2; }
    }
    auto t0 = std::chrono::steady_clock::now();
    const BiSearchResult r = bidirectional_ac_search(start, trivial2(), o);
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    std::cout << "start: " << str(start) << "\n"
              << (r.found ? "FOUND" : (r.limit_reached ? "NOT FOUND (node limit)" : "NOT FOUND")) << ": " << r.message << "\n"
              << "forward nodes " << r.forward_nodes << ", backward nodes " << r.backward_nodes << ", time " << secs << "s\n";
    if (!r.found) return 1;
    std::cout << "path length (primitive official moves): " << r.moves.size() << "\nofficial ids: [";
    for (size_t k = 0; k < r.moves.size(); ++k) std::cout << (k ? ", " : "") << official_id(r.moves[k]);
    std::cout << "]\n";
    if (!out.empty()) {
        std::ofstream f(out);
        for (const Move& m : r.moves) f << str(m) << "\n";
        std::cout << "wrote " << out << "\n";
    }
    return 0;
}
