// targets.hpp -- multi-target table for Experiment B / C.
//
// Every dataset presentation is reduced to its H3 class (cyclic reduction, rotation, inversion, relator order,
// and the 8 signed permutations of the generators) and stored once, together with where it came from.
// A forward state S that lands on a table entry means  S ~ phi(T)  for a dataset presentation T and a signed
// permutation phi; since phi preserves membership in the trivial class, that proves S (and its start state)
// AC-equivalent to something AC-trivial IF T really is AC-trivial. The datasets list presentations only (no
// paths), so a hit alone is not a path: see the TODO notes in membership.cpp.
//
// DATASET LINE FORMAT (Math-AI-Caltech/ACSolverX README): one Python list per line, zero padded, relator 0 in
// the first half and relator 1 in the second half (24 slots each in AC19.txt / AC1M.txt):
//     [1, 2, 1, -2, -1, -2, 0, 0, ... , 1, 1, 1, -2, -2, -2, -2, 0, ...]
// The parser is tolerant (any integers, any separators); zeros are padding and are dropped.
// POOL FORMAT (ours, from pool_convert.py):   <id>: <relator 0 letters> | <relator 1 letters>
#pragma once
#include <fstream>
#include <iostream>
#include <sstream>
#include <unordered_map>

#include "symmetry.hpp"

namespace ac {

inline bool scan_ints(const std::string& line, std::vector<int>& out) {
    out.clear();
    const size_t n = line.size();
    size_t i = 0;
    while (i < n) {
        const bool digit = line[i] >= '0' && line[i] <= '9';
        if (digit || (line[i] == '-' && i + 1 < n && line[i + 1] >= '0' && line[i + 1] <= '9')) {
            bool neg = false;
            if (line[i] == '-') { neg = true; ++i; }
            long v = 0;
            while (i < n && line[i] >= '0' && line[i] <= '9') { v = v * 10 + (line[i] - '0'); ++i; }
            out.push_back((int)(neg ? -v : v));
        } else {
            ++i;
        }
    }
    return !out.empty();
}

// Parses one dataset line. slots > 0 forces the block size (relator 0 = first `slots` entries); otherwise half.
inline bool parse_dataset_line(const std::string& line, Presentation& p, std::string& err, size_t slots = 0) {
    std::vector<int> v;
    if (!scan_ints(line, v)) { err = "no integers"; return false; }
    size_t half = slots ? slots : v.size() / 2;
    if (!slots && (v.size() % 2)) { err = "odd number of entries"; return false; }
    if (v.size() < 2 * half) { err = "fewer entries than 2*slots"; return false; }
    p = Presentation{};
    p.n = 2;
    for (int blk = 0; blk < 2; ++blk) {
        Word w;
        for (size_t k = blk * half; k < (size_t)(blk + 1) * half; ++k) {
            if (v[k] == 0) continue;                        // padding
            if (std::abs(v[k]) > 2) { err = "letter outside {+-1,+-2}"; return false; }
            w.push_back((Letter)v[k]);
        }
        w = reduce(w);
        if (w.empty()) { err = "empty relator"; return false; }
        p.r.push_back(std::move(w));
    }
    return true;
}

struct TargetRec { uint32_t src, line; uint16_t total; };   // line is 1-based within its source file

struct TargetTable {
    struct Source {
        std::string tag, path;
        bool pool = false;
        std::vector<std::string> ids;       // pool sources only
        std::vector<Presentation> pres;     // pool sources only (small)
    };
    std::vector<Source> sources;
    std::vector<TargetRec> recs;            // one record per distinct H3 class
    std::vector<uint32_t> dups;             // further lines that fell into the same class
    std::unordered_map<uint64_t, uint32_t> index;   // H3 key -> record
    size_t lines = 0, bad = 0, duplicates = 0;
};

inline void add_target(TargetTable& t, uint32_t src, uint32_t line, const Presentation& p) {
    const uint64_t k = key_h3(p);
    auto it = t.index.find(k);
    if (it != t.index.end()) { ++t.dups[it->second]; ++t.duplicates; return; }
    t.index.emplace(k, (uint32_t)t.recs.size());
    t.recs.push_back({src, line, (uint16_t)std::min<size_t>(p.total_length(), 65535)});
    t.dups.push_back(0);
}

inline void load_dataset(TargetTable& t, const std::string& path, const std::string& tag, size_t limit = 0,
                         size_t slots = 0) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("cannot open dataset " + path);
    const uint32_t src = (uint32_t)t.sources.size();
    t.sources.push_back({tag, path, false, {}, {}});
    std::string line;
    uint32_t n = 0;
    while (std::getline(f, line)) {
        ++n;
        if (line.find_first_not_of(" \t\r\n") == std::string::npos) continue;
        ++t.lines;
        Presentation p;
        std::string err;
        if (!parse_dataset_line(line, p, err, slots)) {
            if (++t.bad <= 3) std::cerr << "  " << path << ":" << n << ": skipped (" << err << ")\n";
            continue;
        }
        add_target(t, src, n, p);
        if (limit && t.lines >= limit) break;
    }
}

inline void load_pool(TargetTable& t, const std::string& path, const std::string& tag) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("cannot open pool " + path);
    const uint32_t src = (uint32_t)t.sources.size();
    t.sources.push_back({tag, path, true, {}, {}});
    std::string line;
    while (std::getline(f, line)) {
        auto h = line.find('#');
        if (h != std::string::npos) line.resize(h);
        const auto colon = line.find(':'), bar = line.find('|');
        if (colon == std::string::npos || bar == std::string::npos || bar < colon) continue;
        std::vector<int> a, b;
        scan_ints(line.substr(colon + 1, bar - colon - 1), a);
        scan_ints(line.substr(bar + 1), b);
        Word wa, wb;
        for (int x : a) if (x) wa.push_back((Letter)x);
        for (int x : b) if (x) wb.push_back((Letter)x);
        Presentation p;
        p.n = 2;
        p.r = {reduce(wa), reduce(wb)};
        ++t.lines;
        if (p.r[0].empty() || p.r[1].empty()) { ++t.bad; continue; }
        std::string id = line.substr(0, colon);
        id.erase(0, id.find_first_not_of(" \t"));
        id.erase(id.find_last_not_of(" \t") + 1);
        t.sources[src].ids.push_back(id);
        t.sources[src].pres.push_back(p);
        add_target(t, src, (uint32_t)t.sources[src].ids.size(), p);   // line = 1-based index within the pool
    }
}

inline std::string target_label(const TargetTable& t, uint32_t idx) {
    const TargetRec& r = t.recs[idx];
    const auto& s = t.sources[r.src];
    if (s.pool) return s.ids[r.line - 1];
    return s.tag + ":" + std::to_string(r.line);
}

// the presentation behind a record (datasets are re-read from disk, pools are in memory)
inline bool target_presentation(const TargetTable& t, uint32_t idx, Presentation& out) {
    const TargetRec& r = t.recs[idx];
    const auto& s = t.sources[r.src];
    if (s.pool) { out = s.pres[r.line - 1]; return true; }
    std::ifstream f(s.path);
    std::string line;
    for (uint32_t n = 1; std::getline(f, line); ++n)
        if (n == r.line) { std::string err; return parse_dataset_line(line, out, err); }
    return false;
}

}  // namespace ac
