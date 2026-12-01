// batch.cpp -- run greedy (+ optional path shortening) over a pool of 2-generator presentations.
//
// build: g++ -O2 -std=c++17 -pthread -o batch batch.cpp
// usage: batch <pool.txt> [--out-dir DIR] [--max-nodes N] [--max-discovered D] [--max-len L] [--time-limit SEC]
//              [--threads T] [--shorten] [--window W] [--stride S] [--shorten-budget B]
//              [--shorten-time SEC] [--slack K] [--from I] [--to J]
//
// POOL FORMAT (produce it from the official JSONL with pool_convert.py):
//   one presentation per line:   <id>: <relator 1 letters> | <relator 2 letters>
//   letters are signed ints (x = 1, y = 2, inverses negative); '#' starts a comment.
//   e.g.   ak3: 1 2 1 -2 -1 -2 | 1 1 1 -2 -2 -2 -2
//
// MEMORY: each thread holds up to --max-discovered states (about 200 bytes each: ~400 MB at the default
//         2,000,000). Pick  threads x max-discovered  to fit your RAM; hard instances (e.g. AK(3)) hit
//         this limit, not the node limit.
// OUTPUT: DIR/<id>.moves (AC path to the strict target (x,y)), DIR/<id>.core (same path up to a signed
//         permutation, for the cheaper Stable AC finish), DIR/results.csv, DIR/unsolved.txt
// Every written path was replayed from the original presentation to the strict target (x, y).
// Replay it again with ac_check and with the OFFICIAL verifier before submitting.
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <thread>

#include "shorten.hpp"

using namespace ac;
namespace fs = std::filesystem;

struct Job { std::string id; Presentation p; };
struct Row {
    std::string id, status;
    size_t edges = 0, moves_greedy = 0, moves_final = 0, moves_core = 0, expanded = 0, peak = 0;
    double secs = 0;
};
struct Opts {
    std::string out_dir = "out";
    size_t max_nodes = 200000, max_discovered = 2000000, max_len = 50, window = 12, stride = 3, shorten_budget = 4000, slack = 2;
    double time_limit = 20, shorten_time = 30;
    bool shorten = false;
    unsigned threads = 0;
    size_t from = 0, to = SIZE_MAX;
};

static bool parse_job(std::string line, Job& job) {
    auto h = line.find('#');
    if (h != std::string::npos) line.resize(h);
    auto colon = line.find(':'), bar = line.find('|');
    if (colon == std::string::npos || bar == std::string::npos || bar < colon) return false;
    auto trim = [](std::string s) {
        size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    };
    job.id = trim(line.substr(0, colon));
    for (char& c : job.id) if (c == '/' || c == ' ') c = '_';
    job.p = Presentation{};
    job.p.n = 2;
    for (const std::string& part : {line.substr(colon + 1, bar - colon - 1), line.substr(bar + 1)}) {
        std::istringstream ss(part);
        Word w;
        int a;
        while (ss >> a) {
            if (a == 0 || std::abs(a) > 2) return false;
            w.push_back((Letter)a);
        }
        job.p.r.push_back(reduce(w));
    }
    return !job.id.empty() && job.p.r.size() == 2 && !job.p.r[0].empty() && !job.p.r[1].empty();
}

static Row process(const Job& job, const Opts& o) {
    Row row;
    row.id = job.id;
    std::vector<Move> prefix;
    const Presentation root = make_root(job.p, prefix);
    SolveResult R = solve_greedy(root, o.max_nodes, o.max_len, o.time_limit, o.max_discovered);
    row.expanded = R.expanded;
    row.secs = R.secs;
    if (!R.solved) { row.status = "unsolved"; return row; }

    std::vector<Move> moves;
    size_t peak = 0;
    if (!build_moves(job.p, root, prefix, R.edges, moves, &peak)) { row.status = "error"; return row; }
    row.edges = R.edges.size();
    row.moves_greedy = moves.size();
    row.peak = peak;

    std::vector<Edge> bestE = R.edges;
    if (o.shorten) {
        std::vector<Presentation> S = states_of(root, R.edges);
        size_t cap = root.total_length();
        for (const auto& s : S) cap = std::max(cap, s.total_length());
        cap += o.slack;
        std::vector<Edge> E2 = shorten_edges(root, R.edges, cap, o.window, o.shorten_budget, o.stride, o.shorten_time);
        std::vector<Move> moves2;
        size_t peak2 = 0;
        if (build_moves(job.p, root, prefix, E2, moves2, &peak2) && moves2.size() < moves.size()) {
            moves = std::move(moves2);
            row.peak = peak2;
            row.edges = E2.size();
            bestE = E2;
        }
    }
    row.moves_final = moves.size();
    std::vector<Move> core;
    if (build_core_moves(job.p, root, prefix, bestE, core)) {
        row.moves_core = core.size();
        std::ofstream fc(fs::path(o.out_dir) / (job.id + ".core"));
        for (const Move& m : core) fc << str(m) << "\n";
    }
    row.status = "solved";
    std::ofstream fo(fs::path(o.out_dir) / (job.id + ".moves"));
    for (const Move& m : moves) fo << str(m) << "\n";
    return row;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << "usage: batch <pool.txt> [options] (see header comment)\n"; return 2; }
    Opts o;
    for (int a = 2; a < argc; ++a) {
        std::string s = argv[a];
        auto next = [&]() -> std::string { if (a + 1 >= argc) { std::cerr << "missing value for " << s << "\n"; std::exit(2); } return argv[++a]; };
        if (s == "--out-dir") o.out_dir = next();
        else if (s == "--max-nodes") o.max_nodes = std::stoull(next());
        else if (s == "--max-discovered") o.max_discovered = std::stoull(next());
        else if (s == "--max-len") o.max_len = std::stoull(next());
        else if (s == "--time-limit") o.time_limit = std::stod(next());
        else if (s == "--threads") o.threads = (unsigned)std::stoul(next());
        else if (s == "--shorten") o.shorten = true;
        else if (s == "--window") o.window = std::stoull(next());
        else if (s == "--stride") o.stride = std::max<size_t>(1, std::stoull(next()));
        else if (s == "--shorten-budget") o.shorten_budget = std::stoull(next());
        else if (s == "--shorten-time") o.shorten_time = std::stod(next());
        else if (s == "--slack") o.slack = std::stoull(next());
        else if (s == "--from") o.from = std::stoull(next());
        else if (s == "--to") o.to = std::stoull(next());
        else { std::cerr << "unknown option " << s << "\n"; return 2; }
    }
    std::ifstream in(argv[1]);
    if (!in) { std::cerr << "cannot open " << argv[1] << "\n"; return 2; }
    std::vector<Job> jobs;
    std::string line;
    size_t lineno = 0, bad = 0;
    while (std::getline(in, line)) {
        ++lineno;
        Job j;
        if (parse_job(line, j)) jobs.push_back(std::move(j));
        else if (line.find_first_not_of(" \t\r\n") != std::string::npos && line[line.find_first_not_of(" \t\r\n")] != '#') {
            ++bad;
            std::cerr << "skipping unparsable line " << lineno << "\n";
        }
    }
    const size_t lo = std::min(o.from, jobs.size()), hi = std::min(o.to, jobs.size());
    fs::create_directories(o.out_dir);
    unsigned T = o.threads ? o.threads : std::max(1u, std::thread::hardware_concurrency());
    std::cerr << (hi - lo) << " instances, " << T << " threads" << (bad ? ", some lines skipped" : "") << "\n";

    std::vector<Row> rows(hi - lo);
    std::atomic<size_t> next{lo}, done{0};
    std::mutex io;
    auto worker = [&]() {
        for (size_t k; (k = next.fetch_add(1)) < hi;) {
            Row r;
            try { r = process(jobs[k], o); }
            catch (const std::exception& e) { r.id = jobs[k].id; r.status = std::string("exception: ") + e.what(); }
            rows[k - lo] = r;
            size_t d = ++done;
            std::lock_guard<std::mutex> g(io);
            std::cerr << "[" << d << "/" << rows.size() << "] " << r.id << " " << r.status;
            if (r.status == "solved") std::cerr << " moves=" << r.moves_final;
            std::cerr << "\n";
        }
    };
    std::vector<std::thread> th;
    for (unsigned t = 0; t < T; ++t) th.emplace_back(worker);
    for (auto& t : th) t.join();

    std::ofstream csv(fs::path(o.out_dir) / "results.csv"), un(fs::path(o.out_dir) / "unsolved.txt");
    csv << "id,status,search_edges,moves_greedy,moves_final,moves_core,peak_total_length,expanded,seconds\n";
    size_t solved = 0;
    for (const Row& r : rows) {
        csv << r.id << "," << r.status << "," << r.edges << "," << r.moves_greedy << "," << r.moves_final << "," << r.moves_core << ","
            << r.peak << "," << r.expanded << "," << r.secs << "\n";
        if (r.status == "solved") ++solved; else un << r.id << "\n";
    }
    std::cerr << "solved " << solved << " / " << rows.size() << "; see " << o.out_dir << "/results.csv\n";
    return 0;
}
