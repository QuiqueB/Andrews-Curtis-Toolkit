// ac_check.cpp : check a sequence of AC moves against a target presentation
// usage: ac_check <presentation.txt> <moves.txt> [--loose] [--empty] [--maxlen L]
//   default target: strict identity presentation <x1,...,xn | x1,...,xn>
//   --loose : any permutation / sign of single-letter relators
//   --empty : empty presentation (stable endpoint -- confirm with the spec)
//   --maxlen L : fail if any relator ever exceeds length L (if the contest imposes a cap)
#include <fstream>
#include <iostream>
#include <string>

#include "ac_engine.hpp"

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "usage: ac_check <presentation.txt> <moves.txt> [--loose] [--empty] [--maxlen L]\n";
        return 2;
    }
    ac::Target target = ac::Target::Strict;
    size_t maxlen = SIZE_MAX;
    for (int a = 3; a < argc; ++a) {
        std::string s = argv[a];
        if (s == "--loose") target = ac::Target::Loose;
        else if (s == "--empty") target = ac::Target::Empty;
        else if (s == "--maxlen" && a + 1 < argc) maxlen = std::stoul(argv[++a]);
        else { std::cerr << "unknown option " << s << "\n"; return 2; }
    }

    try {
        std::ifstream fp(argv[1]), fm(argv[2]);
        if (!fp || !fm) { std::cerr << "cannot open input files\n"; return 2; }
        ac::Presentation p = ac::read_presentation(fp);
        std::vector<ac::Move> moves = ac::read_moves(fm);

        size_t peak_total = p.total_length(), peak_rel = p.max_length();
        for (size_t k = 0; k < moves.size(); ++k) {
            const char* err = ac::apply(p, moves[k]);
            if (err) {
                std::cout << "FAIL: move " << (k + 1) << " (" << ac::str(moves[k]) << "): " << err << "\n";
                return 1;
            }
            peak_total = std::max(peak_total, p.total_length());
            peak_rel = std::max(peak_rel, p.max_length());
            if (p.max_length() > maxlen) {
                std::cout << "FAIL: move " << (k + 1) << " exceeds --maxlen " << maxlen << "\n";
                return 1;
            }
        }
        std::cout << "moves: " << moves.size() << "\n"
                  << "peak total length: " << peak_total << "   peak relator length: " << peak_rel << "\n"
                  << "final: " << ac::str(p) << "\n";
        if (ac::is_target(p, target)) { std::cout << "RESULT: PASS\n"; return 0; }
        std::cout << "RESULT: FAIL (final state is not the target)\n";
        return 1;
    } catch (const std::exception& e) {
        std::cout << "FAIL: " << e.what() << "\n";
        return 2;
    }
}
