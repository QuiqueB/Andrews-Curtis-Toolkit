// bidir_raw.hpp -- bidirectional BFS on the RAW rank-2 AC graph (the 14 official moves, exact states).
//
// Contributed by the user (moved here from ac_engine.hpp so the engine header stays small); logic unchanged.
//
// This searches the ordinary (unstabilized) rank-2 AC graph:
//   forward root  = the exact ac-00399 presentation   (AK(3) with relators rotated / reordered)
//   backward root = <x,y | x,y>
// ADD/REM are deliberately excluded. Relators remain freely reduced but are NOT cyclically reduced:
// conjugation is an explicit primitive move. A meeting state yields a concrete move list start -> goal.
//
// ROLE IN THE PROJECT: this is the exact official move graph with no quotient, so it is a ground-truth tool for
// SHORT paths (calibration of greedy/shorten against true primitive distances, unit tests). It cannot reach deep:
// the raw graph grows ~9x per level (see docs/experiment_A_results.md), so 500k nodes per side cover about 5-6
// moves each. Deep searches belong to the canonical-class machinery (H1/H3 keys, GS edges).
#pragma once
#include <limits>
#include <string>
#include <unordered_map>

#include "ac_engine.hpp"

namespace ac {

// <x,y | y^-1 x^-1 y^-1 x y x, y^-4 x^3>
inline Presentation ac00399() {
    Presentation p;
    p.n = 2;
    p.r = {
        {-2, -1, -2, 1, 2, 1},
        {-2, -2, -2, -2, 1, 1, 1}
    };
    return p;
}

inline Presentation trivial2() {
    Presentation p;
    p.n = 2;
    p.r = {{1}, {2}};
    return p;
}

// A binary, unambiguous key. The relator order and exact words are significant.
inline std::string state_key(const Presentation& p) {
    std::string key;
    key.push_back(static_cast<char>(p.n));
    key.push_back(static_cast<char>(p.r.size()));
    for (const Word& w : p.r) {
        const uint32_t len = static_cast<uint32_t>(w.size());
        for (int b = 0; b < 4; ++b)
            key.push_back(static_cast<char>((len >> (8 * b)) & 0xff));
        for (Letter a : w)
            key.push_back(static_cast<char>(static_cast<uint8_t>(a)));
    }
    return key;
}

// All 14 rank-2 primitive AC moves from the move-ID convention.
inline std::vector<Move> rank2_ac_moves() {
    std::vector<Move> moves;
    moves.reserve(14);
    moves.push_back(INV(0));
    moves.push_back(INV(1));
    moves.push_back(MUL(0, 1));
    moves.push_back(MULI(0, 1));
    moves.push_back(MUL(1, 0));
    moves.push_back(MULI(1, 0));
    for (int i = 0; i < 2; ++i) {
        moves.push_back(CONJ(i, -1));
        moves.push_back(CONJ(i,  1));
        moves.push_back(CONJ(i, -2));
        moves.push_back(CONJ(i,  2));
    }
    return moves;
}

struct BiSearchOptions {
    // Hard bounds: these are practical search controls, not mathematical facts.
    size_t max_total_length = 36;
    size_t max_nodes_per_side = 500000;
    int max_depth_per_side = 18;
};

struct BiSearchNode {
    Presentation p;
    size_t parent = std::numeric_limits<size_t>::max();
    Move from_parent{};
    int depth = 0;
};

struct BiSearchSide {
    std::vector<BiSearchNode> nodes;
    std::unordered_map<std::string, size_t> seen;
    std::vector<size_t> frontier;
};

struct BiSearchResult {
    bool found = false;
    bool limit_reached = false;
    std::vector<Move> moves;  // forward sequence: start -> goal
    Presentation meeting;
    size_t forward_nodes = 0;
    size_t backward_nodes = 0;
    std::string message;
};

inline void init_side(BiSearchSide& side, const Presentation& root) {
    side.nodes.push_back(BiSearchNode{root});
    side.seen.emplace(state_key(root), 0);
    side.frontier.push_back(0);
}

// Expand one complete BFS layer. If a meeting is found, meeting_index is the
// newly inserted node in 'own'; other_index is its counterpart in 'other'.
inline bool expand_layer(
    BiSearchSide& own,
    const BiSearchSide& other,
    const std::vector<Move>& moves,
    const BiSearchOptions& options,
    size_t& meeting_index,
    size_t& other_index,
    bool& limit_reached
) {
    std::vector<size_t> next_frontier;

    for (size_t node_index : own.frontier) {
        // Copy before appending nodes: appending may reallocate own.nodes.
        const Presentation current = own.nodes[node_index].p;
        const int next_depth = own.nodes[node_index].depth + 1;
        if (next_depth > options.max_depth_per_side) continue;

        for (const Move& move : moves) {
            Presentation child = current;
            if (apply(child, move) != nullptr) continue;
            if (child.total_length() > options.max_total_length) continue;

            const std::string key = state_key(child);
            if (own.seen.find(key) != own.seen.end()) continue;

            if (own.nodes.size() >= options.max_nodes_per_side) {
                limit_reached = true;
                return false;
            }

            const size_t child_index = own.nodes.size();
            own.nodes.push_back(BiSearchNode{child, node_index, move, next_depth});
            own.seen.emplace(key, child_index);
            next_frontier.push_back(child_index);

            auto hit = other.seen.find(key);
            if (hit != other.seen.end()) {
                meeting_index = child_index;
                other_index = hit->second;
                own.frontier.swap(next_frontier);
                return true;
            }
        }
    }

    own.frontier.swap(next_frontier);
    return false;
}

inline std::vector<Move> reconstruct_forward(
    const BiSearchSide& forward,
    size_t forward_meeting,
    const BiSearchSide& backward,
    size_t backward_meeting
) {
    const size_t root = std::numeric_limits<size_t>::max();
    std::vector<Move> left, right;

    // Root -> meeting on the forward side.
    for (size_t k = forward_meeting; forward.nodes[k].parent != root;
         k = forward.nodes[k].parent) {
        left.push_back(forward.nodes[k].from_parent);
    }
    std::reverse(left.begin(), left.end());

    // Meeting -> root on the backward side. Each stored edge was traversed
    // outward from the trivial presentation, so invert it to travel back.
    for (size_t k = backward_meeting; backward.nodes[k].parent != root;
         k = backward.nodes[k].parent) {
        std::vector<Move> inv = inverse_sequence(backward.nodes[k].from_parent);
        right.insert(right.end(), inv.begin(), inv.end());
    }

    left.insert(left.end(), right.begin(), right.end());
    return left;
}

inline BiSearchResult bidirectional_ac_search(
    const Presentation& start = ac00399(),
    const Presentation& goal = trivial2(),
    const BiSearchOptions& options = BiSearchOptions{}
) {
    BiSearchResult result;

    if (start.n != 2 || goal.n != 2 ||
        start.r.size() != 2 || goal.r.size() != 2) {
        result.message = "This search is restricted to balanced rank-2 presentations.";
        return result;
    }
    for (const Word& w : start.r)
        if (!is_reduced(w)) {
            result.message = "Start presentation contains an invalid or unreduced relator.";
            return result;
        }
    for (const Word& w : goal.r)
        if (!is_reduced(w)) {
            result.message = "Goal presentation contains an invalid or unreduced relator.";
            return result;
        }

    if (start == goal) {
        result.found = true;
        result.meeting = start;
        result.message = "Start and goal are identical.";
        return result;
    }

    BiSearchSide forward, backward;
    init_side(forward, start);
    init_side(backward, goal);
    const std::vector<Move> moves = rank2_ac_moves();

    while (!forward.frontier.empty() && !backward.frontier.empty()) {
        size_t fmeet = 0, bmeet = 0;
        bool limit = false;
        bool found = false;

        // Expand the smaller current layer, but always expand a whole layer.
        if (forward.frontier.size() <= backward.frontier.size()) {
            found = expand_layer(forward, backward, moves, options,
                                 fmeet, bmeet, limit);
        } else {
            size_t b_index = 0, f_index = 0;
            found = expand_layer(backward, forward, moves, options,
                                 b_index, f_index, limit);
            if (found) {
                fmeet = f_index;
                bmeet = b_index;
            }
        }

        if (found) {
            result.found = true;
            result.moves = reconstruct_forward(forward, fmeet, backward, bmeet);
            result.meeting = forward.nodes[fmeet].p;

            // Defensive verification: the returned sequence must replay exactly.
            Presentation check = start;
            for (const Move& m : result.moves) {
                if (apply(check, m) != nullptr) {
                    result.found = false;
                    result.moves.clear();
                    result.message = "Internal error: reconstructed move sequence did not replay.";
                    break;
                }
            }
            if (result.found && !(check == goal)) {
                result.found = false;
                result.moves.clear();
                result.message = "Internal error: replay endpoint differs from the goal.";
            }
            if (result.found)
                result.message = "Found and replay-verified an ordinary rank-2 AC sequence.";
            result.forward_nodes = forward.nodes.size();
            result.backward_nodes = backward.nodes.size();
            return result;
        }

        if (limit) {
            result.limit_reached = true;
            result.message = "Node limit reached; increase max_nodes_per_side or tighten the search.";
            result.forward_nodes = forward.nodes.size();
            result.backward_nodes = backward.nodes.size();
            return result;
        }
    }

    result.message = "No path found within the configured depth and relator-length bounds.";
    result.forward_nodes = forward.nodes.size();
    result.backward_nodes = backward.nodes.size();
    return result;
}

inline std::string format_moves(const std::vector<Move>& moves) {
    std::ostringstream out;
    for (size_t i = 0; i < moves.size(); ++i)
        out << (i + 1) << ": " << str(moves[i]) << '\n';
    return out.str();
}

}  // namespace ac
