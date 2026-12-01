// ac_engine.hpp -- Andrews-Curtis move engine (header-only, C++17)
//
// CONVENTIONS -- verify every one against the official SAIR spec before trusting results:
//  * Letters: +k = x_k, -k = x_k^{-1}, k = 1..MAX_GEN. Relators are stored FREELY reduced.
//  * Relators are NOT cyclically reduced: conjugation is a counted move, so the exact word matters.
//  * Relator order and generator names matter (no free swaps); a swap must be simulated with moves.
//  * AC4/AC5 (stabilization) semantics below are an ASSUMPTION about the official definition.
//  * Only PRIMITIVE moves are counted. Macros (search side) must expand to these before scoring.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <istream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace ac {

constexpr int MAX_GEN = 8;

using Letter = int8_t;  // nonzero
using Word = std::vector<Letter>;

// ---------------------------------------------------------------- free-group words
inline void push_reduced(Word& w, Letter a) {
    if (!w.empty() && w.back() == -a) w.pop_back();
    else w.push_back(a);
}

inline Word reduce(const Word& w) {
    Word out;
    out.reserve(w.size());
    for (Letter a : w) push_reduced(out, a);
    return out;
}

inline Word inverse(const Word& w) {
    Word out(w.rbegin(), w.rend());
    for (auto& a : out) a = -a;
    return out;
}

// a, b must already be freely reduced; result is freely reduced.
inline Word multiply(const Word& a, const Word& b) {
    Word out = a;
    out.reserve(a.size() + b.size());
    for (Letter c : b) push_reduced(out, c);
    return out;
}

// g^{-1} w g, w freely reduced, result freely reduced.
inline Word conjugate(const Word& w, Letter g) {
    Word out;
    out.reserve(w.size() + 2);
    out.push_back(-g);
    for (Letter c : w) push_reduced(out, c);
    push_reduced(out, g);
    return out;
}

inline bool is_reduced(const Word& w) {
    for (size_t k = 0; k < w.size(); ++k) {
        if (w[k] == 0 || std::abs(w[k]) > MAX_GEN) return false;
        if (k && w[k] == -w[k - 1]) return false;
    }
    return true;
}

// ---------------------------------------------------------------- presentations
struct Presentation {
    int n = 0;             // number of generators
    std::vector<Word> r;   // relators (balanced presentations: r.size() == n)

    size_t total_length() const {
        size_t s = 0;
        for (auto& w : r) s += w.size();
        return s;
    }
    size_t max_length() const {
        size_t m = 0;
        for (auto& w : r) m = std::max(m, w.size());
        return m;
    }
    bool operator==(const Presentation& o) const { return n == o.n && r == o.r; }
};

inline std::string str(const Word& w) {
    if (w.empty()) return "1";
    std::string s;
    for (Letter a : w) {
        s += char((a > 0 ? 'a' : 'A') + (std::abs(a) - 1));  // a=x1, A=x1^-1, b=x2, ...
    }
    return s;
}
inline std::string str(const Presentation& p) {
    std::string s = "n=" + std::to_string(p.n) + " |";
    for (auto& w : p.r) s += " " + str(w);
    return s;
}

// AK(3) = < x, y | x y x = y x y, x^3 = y^4 >
inline Presentation ak3() {
    Presentation p;
    p.n = 2;
    p.r = {{1, 2, 1, -2, -1, -2}, {1, 1, 1, -2, -2, -2, -2}};
    return p;
}

// ---------------------------------------------------------------- primitive moves
enum class MoveType : uint8_t {
    INV = 1,   // AC1: r_i -> r_i^{-1}
    MUL = 2,   // AC2: r_i -> r_i * r_j        (j != i)
    CONJ = 3,  // AC3: r_i -> g^{-1} r_i g     (g = +-k, 1 <= k <= n)
    ADD = 4,   // AC4: add generator x_{n+1} and relator x_{n+1} (appended last)
    REM = 5,   // AC5: inverse of ADD (last relator is exactly x_n, x_n occurs nowhere else)
    MULI = 6   // AC2': r_i -> r_i * r_j^{-1}  (j != i)   -- ONE move in the official move set
};

struct Move {
    MoveType t = MoveType::INV;
    int8_t i = 0, j = 0, g = 0;  // i, j: 0-based relator indices (files use 1-based)
};

inline Move INV(int i) { return {MoveType::INV, (int8_t)i, 0, 0}; }
inline Move MUL(int i, int j) { return {MoveType::MUL, (int8_t)i, (int8_t)j, 0}; }
inline Move CONJ(int i, int g) { return {MoveType::CONJ, (int8_t)i, 0, (int8_t)g}; }
inline Move MULI(int i, int j) { return {MoveType::MULI, (int8_t)i, (int8_t)j, 0}; }
inline Move ADD() { return {MoveType::ADD, 0, 0, 0}; }
inline Move REM() { return {MoveType::REM, 0, 0, 0}; }

inline std::string str(const Move& m) {
    switch (m.t) {
        case MoveType::INV:  return "INV " + std::to_string(m.i + 1);
        case MoveType::MUL:  return "MUL " + std::to_string(m.i + 1) + " " + std::to_string(m.j + 1);
        case MoveType::CONJ: return "CONJ " + std::to_string(m.i + 1) + " " + std::to_string(m.g);
        case MoveType::MULI: return "MULI " + std::to_string(m.i + 1) + " " + std::to_string(m.j + 1);
        case MoveType::ADD:  return "ADD";
        case MoveType::REM:  return "REM";
    }
    return "?";
}

// Applies m to p. Returns nullptr on success, or an error message (p unchanged).
inline const char* apply(Presentation& p, const Move& m) {
    const int nr = (int)p.r.size();
    switch (m.t) {
        case MoveType::INV:
            if (m.i < 0 || m.i >= nr) return "relator index out of range";
            p.r[m.i] = inverse(p.r[m.i]);
            return nullptr;
        case MoveType::MUL:
            if (m.i < 0 || m.i >= nr || m.j < 0 || m.j >= nr) return "relator index out of range";
            if (m.i == m.j) return "MUL needs i != j";
            p.r[m.i] = multiply(p.r[m.i], p.r[m.j]);
            return nullptr;
        case MoveType::MULI:
            if (m.i < 0 || m.i >= nr || m.j < 0 || m.j >= nr) return "relator index out of range";
            if (m.i == m.j) return "MULI needs i != j";
            p.r[m.i] = multiply(p.r[m.i], inverse(p.r[m.j]));
            return nullptr;
        case MoveType::CONJ:
            if (m.i < 0 || m.i >= nr) return "relator index out of range";
            if (m.g == 0 || std::abs(m.g) > p.n) return "conjugating letter out of range";
            p.r[m.i] = conjugate(p.r[m.i], m.g);
            return nullptr;
        case MoveType::ADD:
            if (p.n >= MAX_GEN) return "generator limit reached";
            p.n += 1;
            p.r.push_back(Word{(Letter)p.n});
            return nullptr;
        case MoveType::REM: {
            if (p.n < 1 || nr != p.n) return "REM needs a balanced presentation with n >= 1";
            if (p.r.back() != Word{(Letter)p.n}) return "last relator must be exactly x_n";
            for (int k = 0; k + 1 < nr; ++k)
                for (Letter a : p.r[k])
                    if (std::abs(a) == p.n) return "x_n still occurs in another relator";
            p.r.pop_back();
            p.n -= 1;
            return nullptr;
        }
    }
    return "unknown move";
}

// The inverse of ONE primitive move, as a sequence of primitive moves (so cost is explicit).
// With the official move set every move has a single-move inverse (MUL <-> MULI).
inline std::vector<Move> inverse_sequence(const Move& m) {
    switch (m.t) {
        case MoveType::INV:  return {m};
        case MoveType::MUL:  return {MULI(m.i, m.j)};
        case MoveType::MULI: return {MUL(m.i, m.j)};
        case MoveType::CONJ: return {CONJ(m.i, -m.g)};
        case MoveType::ADD:  return {REM()};
        case MoveType::REM:  return {ADD()};
    }
    return {};
}

// Official move id (SAIR spec ac-r2-v1 / sac-r8-v1) of a primitive move; -1 if it has none at rank 2.
//   0,1: invert r0,r1 | 2: r0*=r1 | 3: r0*=r1^-1 | 4: r1*=r0 | 5: r1*=r0^-1
//   6..13: conjugations, id = 6 + 4*i + {g=-1:0, g=+1:1, g=-2:2, g=+2:3}   (our CONJ(i,g) = g^-1 r g)
//   14: stabilize | 15+i: destabilize relator i
inline int official_id(const Move& m, int nrel = 2) {
    switch (m.t) {
        case MoveType::INV:  return (m.i == 0 || m.i == 1) ? m.i : -1;
        case MoveType::MUL:  return (m.i == 0 && m.j == 1) ? 2 : (m.i == 1 && m.j == 0) ? 4 : -1;
        case MoveType::MULI: return (m.i == 0 && m.j == 1) ? 3 : (m.i == 1 && m.j == 0) ? 5 : -1;
        case MoveType::CONJ: {
            if (m.i != 0 && m.i != 1) return -1;
            int base = m.g == -1 ? 0 : m.g == 1 ? 1 : m.g == -2 ? 2 : m.g == 2 ? 3 : -1;
            return base < 0 ? -1 : 6 + 4 * m.i + base;
        }
        case MoveType::ADD: return 14;
        case MoveType::REM: return 15 + (nrel - 1);
    }
    return -1;
}

// ---------------------------------------------------------------- target test
// strict : relator i is exactly x_{i+1}          (the identity presentation <x,y | x,y>)
// loose  : every relator is a single letter +-x_k, covering each generator exactly once
// empty  : n == 0 (the empty presentation, for the stable endpoint -- CHECK THE SPEC)
enum class Target { Strict, Loose, Empty };

inline bool is_target(const Presentation& p, Target t) {
    if (t == Target::Empty) return p.n == 0 && p.r.empty();
    if ((int)p.r.size() != p.n) return false;
    if (t == Target::Strict) {
        for (int k = 0; k < p.n; ++k)
            if (p.r[k] != Word{(Letter)(k + 1)}) return false;
        return true;
    }
    std::vector<bool> seen(p.n + 1, false);
    for (auto& w : p.r) {
        if (w.size() != 1) return false;
        int k = std::abs(w[0]);
        if (k < 1 || k > p.n || seen[k]) return false;
        seen[k] = true;
    }
    return true;
}

// ---------------------------------------------------------------- text I/O (placeholder format)
// Presentation file:  line 1 = n ; next n lines = relator as space-separated signed ints
//                     (an empty line is the empty word).
// Moves file:         one move per line:  INV i | MUL i j | MULI i j | CONJ i g | ADD | REM   ('#' = comment)
//                     i, j are 1-based relator indices; g is a signed 1-based generator.
// Replace these two readers with an adapter for the OFFICIAL formats once you have read the spec.
inline Presentation read_presentation(std::istream& in) {
    Presentation p;
    std::string line;
    if (!std::getline(in, line)) throw std::runtime_error("empty presentation file");
    p.n = std::stoi(line);
    if (p.n < 0 || p.n > MAX_GEN) throw std::runtime_error("bad generator count");
    for (int k = 0; k < p.n; ++k) {
        if (!std::getline(in, line)) throw std::runtime_error("missing relator line");
        std::istringstream ss(line);
        Word w;
        int a;
        while (ss >> a) {
            if (a == 0 || std::abs(a) > p.n) throw std::runtime_error("letter out of range");
            w.push_back((Letter)a);
        }
        p.r.push_back(reduce(w));
    }
    return p;
}

inline std::vector<Move> read_moves(std::istream& in) {
    std::vector<Move> mv;
    std::string line;
    int lineno = 0;
    while (std::getline(in, line)) {
        ++lineno;
        auto hash = line.find('#');
        if (hash != std::string::npos) line.resize(hash);
        std::istringstream ss(line);
        std::string op;
        if (!(ss >> op)) continue;
        int i = 0, j = 0, g = 0;
        auto fail = [&](const char* msg) {
            throw std::runtime_error("moves line " + std::to_string(lineno) + ": " + msg);
        };
        if (op == "INV") { if (!(ss >> i)) fail("INV i"); mv.push_back(INV(i - 1)); }
        else if (op == "MUL") { if (!(ss >> i >> j)) fail("MUL i j"); mv.push_back(MUL(i - 1, j - 1)); }
        else if (op == "MULI") { if (!(ss >> i >> j)) fail("MULI i j"); mv.push_back(MULI(i - 1, j - 1)); }
        else if (op == "CONJ") { if (!(ss >> i >> g)) fail("CONJ i g"); mv.push_back(CONJ(i - 1, g)); }
        else if (op == "ADD") mv.push_back(ADD());
        else if (op == "REM") mv.push_back(REM());
        else fail("unknown move");
    }
    return mv;
}

}  // namespace ac
