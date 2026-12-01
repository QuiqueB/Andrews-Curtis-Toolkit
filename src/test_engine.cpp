// test_engine.cpp -- self-tests. These catch engine bugs but NOT convention mismatches with the
// official verifier; for that, also replay random paths through the official verifier and diff.
#include <iostream>
#include <random>

#include "ac_engine.hpp"

#define CHECK(...)                                                              \
    do {                                                                        \
        if (!(__VA_ARGS__)) {                                                   \
            std::cerr << "CHECK FAILED line " << __LINE__ << ": " #__VA_ARGS__ "\n"; \
            return 1;                                                           \
        }                                                                       \
    } while (0)

using namespace ac;

static Move random_move(const Presentation& p, std::mt19937_64& rng) {
    int nr = (int)p.r.size();
    switch (rng() % 4) {
        case 0: return INV((int)(rng() % nr));
        case 1: {
            int i = (int)(rng() % nr), j = (int)(rng() % (nr - 1));
            if (j >= i) ++j;
            return MUL(i, j);
        }
        case 2: {
            int i = (int)(rng() % nr), j = (int)(rng() % (nr - 1));
            if (j >= i) ++j;
            return MULI(i, j);
        }
        default: {
            int g = 1 + (int)(rng() % p.n);
            if (rng() & 1) g = -g;
            return CONJ((int)(rng() % nr), g);
        }
    }
}

int main() {
    // --- word-level sanity
    CHECK(reduce(Word{1, -1, 2}) == Word{2});
    CHECK(multiply(Word{1, 2}, Word{-2, -1}).empty());
    CHECK(conjugate(Word{1, 2}, 1) == Word{2, 1});          // x^-1 (x y) x = y x
    CHECK(inverse(Word{1, -2, 3}) == (Word{-3, 2, -1}));

    // --- random walk from AK(3) with a length cap, then undo it exactly
    std::mt19937_64 rng(12345);
    const Presentation start = ak3();
    for (int trial = 0; trial < 200; ++trial) {
        Presentation p = start;
        std::vector<Move> applied;
        for (int step = 0; step < 400; ++step) {
            Move m = random_move(p, rng);
            Presentation q = p;
            CHECK(apply(q, m) == nullptr);
            if (q.total_length() > 60) continue;  // cap, like a search ceiling
            for (auto& w : q.r) CHECK(is_reduced(w));
            p = q;
            applied.push_back(m);
        }
        for (size_t k = applied.size(); k-- > 0;)
            for (const Move& mm : inverse_sequence(applied[k])) CHECK(apply(p, mm) == nullptr);
        CHECK(p == start);
    }

    // --- official ids (spec table ac-r2-v1)
    CHECK(official_id(INV(0)) == 0 && official_id(INV(1)) == 1);
    CHECK(official_id(MUL(0, 1)) == 2 && official_id(MULI(0, 1)) == 3);
    CHECK(official_id(MUL(1, 0)) == 4 && official_id(MULI(1, 0)) == 5);
    CHECK(official_id(CONJ(0, -1)) == 6 && official_id(CONJ(0, 1)) == 7);   // x r x^-1 ; x^-1 r x
    CHECK(official_id(CONJ(0, -2)) == 8 && official_id(CONJ(0, 2)) == 9);   // y r y^-1 ; y^-1 r y
    CHECK(official_id(CONJ(1, -1)) == 10 && official_id(CONJ(1, 1)) == 11);
    CHECK(official_id(CONJ(1, -2)) == 12 && official_id(CONJ(1, 2)) == 13);
    {   // spec: id 7 is r0 <- x^-1 r0 x, id 9 is r0 <- y^-1 r0 y, id 3 is r0 <- r0 r1^-1
        Presentation p; p.n = 2; p.r = {{1, 2}, {2}};
        CHECK(apply(p, MULI(0, 1)) == nullptr && p.r[0] == Word{1});
        Presentation q; q.n = 2; q.r = {{1, 2}, {2}};
        CHECK(apply(q, CONJ(0, 1)) == nullptr && q.r[0] == (Word{2, 1}));
    }

    // --- stabilization round trip
    {
        Presentation p = start;
        CHECK(apply(p, ADD()) == nullptr);
        CHECK(p.n == 3 && p.r.size() == 3 && p.r[2] == Word{3});
        CHECK(apply(p, CONJ(0, 3)) == nullptr);   // allowed: g = x_3 is now a valid letter
        CHECK(apply(p, CONJ(0, -3)) == nullptr);
        CHECK(apply(p, REM()) == nullptr);
        CHECK(p == start);
        Presentation q = start;
        CHECK(apply(q, REM()) != nullptr);        // last relator is not x_n
    }

    // --- invalid moves must leave the state untouched
    {
        Presentation p = start;
        CHECK(apply(p, MUL(0, 0)) != nullptr);
        CHECK(apply(p, INV(5)) != nullptr);
        CHECK(apply(p, CONJ(0, 7)) != nullptr);
        CHECK(p == start);
    }

    // --- targets
    {
        Presentation p;
        p.n = 2;
        p.r = {{1}, {2}};
        CHECK(is_target(p, Target::Strict) && is_target(p, Target::Loose));
        p.r = {{2}, {-1}};
        CHECK(!is_target(p, Target::Strict) && is_target(p, Target::Loose));
        p.r = {{1}, {1}};
        CHECK(!is_target(p, Target::Loose));
        Presentation e;
        CHECK(is_target(e, Target::Empty));
    }

    std::cout << "all tests passed\n";
    return 0;
}
