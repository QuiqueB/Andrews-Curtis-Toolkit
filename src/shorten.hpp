// shorten.hpp -- shortens a solved path (sequence of search edges) by primitive-move cost.
//
// For each window of the path, run Dijkstra from the state S_i with PRIMITIVE cost as edge weight,
// pruned at the old cost of the window. If some later state S_j in the window is reached more
// cheaply, splice the cheaper route in and re-realize the rest of the path (cheapest edge to each
// remaining state, because rotation representatives change the rotation costs).
// Paths stay valid by construction; build_moves() replays the final result from the original
// presentation, so a bug here can only make a path longer or rejected, never silently wrong.
#pragma once
#include "greedy_core.hpp"

namespace ac {

inline std::vector<Presentation> states_of(const Presentation& root, const std::vector<Edge>& E) {
    std::vector<Presentation> S{root};
    for (const Edge& e : E) S.push_back(edge_result(S.back(), e));
    return S;
}

inline size_t path_cost(const std::vector<Presentation>& S, const std::vector<Edge>& E) {
    size_t c = 0;
    for (size_t t = 0; t < E.size(); ++t) c += edge_cost(S[t], E[t]);
    return c;
}

// cheapest edge from `cur` to each state in keys[from+1 ..]; false if some step has no edge
inline bool realize_tail(Presentation cur, const std::vector<uint64_t>& keys, size_t from, size_t max_total,
                         std::vector<Edge>& out) {
    for (size_t t = from; t + 1 < keys.size(); ++t) {
        bool ok = false;
        uint32_t bestc = UINT32_MAX;
        Edge be;
        Presentation bq;
        for_each_neighbor(cur, max_total, [&](const Edge& e, Presentation& q, uint32_t cost) {
            if (cost < bestc && key_of(q) == keys[t + 1]) { bestc = cost; be = e; bq = q; ok = true; }
        });
        if (!ok) return false;
        out.push_back(be);
        cur = std::move(bq);
    }
    return true;
}

struct ShortenStats { size_t cost_before = 0, cost_after = 0, splices = 0; };

inline std::vector<Edge> shorten_edges(const Presentation& root, std::vector<Edge> E, size_t max_total,
                                       size_t window, size_t budget, size_t stride, double time_limit,
                                       ShortenStats* st = nullptr) {
    auto t0 = std::chrono::steady_clock::now();
    auto elapsed = [&]() { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
    std::vector<Presentation> S = states_of(root, E);
    size_t cost = path_cost(S, E);
    ShortenStats local;
    local.cost_before = cost;

    bool improved = true;
    while (improved && elapsed() < time_limit) {
        improved = false;
        for (size_t i = 0; i < E.size() && elapsed() < time_limit; i += stride) {
            const size_t m = E.size();
            std::vector<uint64_t> keys(S.size());
            for (size_t t = 0; t < S.size(); ++t) keys[t] = key_of(S[t]);

            const size_t jmax = std::min(m, i + window);
            std::unordered_map<uint64_t, size_t> target;
            std::vector<uint32_t> D(jmax + 1, 0);
            uint32_t acc = 0;
            for (size_t t = i; t < jmax; ++t) {
                acc += edge_cost(S[t], E[t]);
                D[t + 1] = acc;
                target[keys[t + 1]] = t + 1;
            }
            const uint32_t H = acc;
            if (H <= 1) continue;

            struct DNode { uint32_t parent; Edge e; };
            struct DEntry { uint32_t g; uint32_t id; Presentation p; };
            auto cmp = [](const DEntry& a, const DEntry& b) { return a.g > b.g; };
            std::priority_queue<DEntry, std::vector<DEntry>, decltype(cmp)> pq(cmp);
            std::vector<DNode> nodes{{UINT32_MAX, Edge{}}};
            std::unordered_map<uint64_t, uint32_t> best;
            best[keys[i]] = 0;
            pq.push({0, 0, S[i]});
            size_t expanded = 0;
            uint32_t bestSave = 0, bestNode = 0;
            size_t bestJ = 0;
            while (!pq.empty() && expanded < budget) {
                DEntry cur = std::move(const_cast<DEntry&>(pq.top()));
                pq.pop();
                auto it = best.find(key_of(cur.p));
                if (it != best.end() && it->second < cur.g) continue;  // stale entry
                ++expanded;
                for_each_neighbor(cur.p, max_total, [&](const Edge& e, Presentation& q, uint32_t c) {
                    const uint32_t ng = cur.g + c;
                    if (ng >= H) return;
                    const uint64_t k = key_of(q);
                    auto b = best.find(k);
                    if (b != best.end() && b->second <= ng) return;
                    best[k] = ng;
                    const uint32_t id = (uint32_t)nodes.size();
                    nodes.push_back({cur.id, e});
                    auto tj = target.find(k);
                    if (tj != target.end() && ng < D[tj->second] && D[tj->second] - ng > bestSave) {
                        bestSave = D[tj->second] - ng;
                        bestNode = id;
                        bestJ = tj->second;
                    }
                    pq.push({ng, id, std::move(q)});
                });
            }
            if (bestSave == 0) continue;

            std::vector<Edge> chain;
            for (uint32_t id = bestNode; nodes[id].parent != UINT32_MAX; id = nodes[id].parent)
                chain.push_back(nodes[id].e);
            std::reverse(chain.begin(), chain.end());
            Presentation cur = S[i];
            for (const Edge& e : chain) cur = edge_result(cur, e);
            if (key_of(cur) != keys[bestJ]) continue;  // should not happen; stay safe

            std::vector<Edge> tail;
            if (!realize_tail(cur, keys, bestJ, max_total, tail)) continue;
            std::vector<Edge> newE(E.begin(), E.begin() + i);
            newE.insert(newE.end(), chain.begin(), chain.end());
            newE.insert(newE.end(), tail.begin(), tail.end());
            std::vector<Presentation> newS = states_of(root, newE);
            const size_t newCost = path_cost(newS, newE);
            if (newCost < cost) {
                E = std::move(newE);
                S = std::move(newS);
                cost = newCost;
                improved = true;
                ++local.splices;
            }
        }
    }
    local.cost_after = cost;
    if (st) *st = local;
    return E;
}

}  // namespace ac
