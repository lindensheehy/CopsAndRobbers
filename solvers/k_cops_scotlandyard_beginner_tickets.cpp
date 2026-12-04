/*
    k_cops_scotlandyard_beginner_tickets.cpp

    The Scotland Yard BEGINNER rules (docs/beginner_rules/beginner_rules_brief.md), as solved by
    k_cops_scotlandyard_beginner.cpp, plus the robber's DOUBLE-MOVE ticket and BLACK ticket.

    Question answered:
        From the fixed starting positions, can the cops GUARANTEE a capture within the game length,
        no matter how the robber plays (including how he uses his tickets)?

    Base rules (unchanged from the beginner solver):
        - The robber moves first in every round, then the cops.
        - Every piece must move every turn (no self edges, no passing).
        - Two cops may never share a station. Cops move one at a time in any order (no swaps/rotations).
        - The robber may never move onto a cop. If he has no free station, the cops win.
        - A cop landing on the robber's station is a capture (even while the robber is hidden).
        - If the cops have no legal joint move on their turn, the cops lose (our own rule).
        - In a hidden round, the cops pick their move without knowing where the robber went. He is
          visible again before his next move.
        - The robber wins if every round is played without a capture.

    Tickets (meeting 22; agreed interpretation):
        - DOUBLE MOVE: the robber moves twice in a row. The two steps are rounds t and t+1. The cops
          do not move in round t (they are frozen) and do move after the second step, so a double move
          uses up two rounds. Each step is hidden or visible according to its own round (a double move
          into hidden round 3 shows the first step, then hides the second). Neither step may land on a
          cop; the second step may return to where the first one started. It cannot start in the last
          round, since there is no round after it.
        - BLACK TICKET: an "invisible move". The robber hides one move that would otherwise be visible;
          the cops move blind, and he is visible again before his next move, exactly like a hidden
          round. Using one on an already hidden move does nothing. Each step of a double move can use
          its own black ticket.
        - The cops know which tickets have been played (they see the robber vanish, or that their own
          turn is skipped), but not where a hidden move went. Transport types play no part.
        - Ticket counts: SYB_DOUBLE (default 1) and SYB_BLACK (default 1).

    Method (backwards induction, one table per round and per number of tickets left):

        WIN[t][d][b][C] = the set of robber stations r such that, at the START of round t (robber to
                          move), with the cops on C, the robber visibly on r, and d double / b black
                          tickets left, the cops can force a capture before the game ends.

        WIN[R+1] is empty. A double move reads two rounds ahead, so three round layers are kept (two
        for d = all double tickets left, which no double move can lead to).
        Below, "after X" means the set of positions after the cops' reply M:
            COVER_X(M) = M | WIN[X][M]        GOOD_X = union over legal M of COVER_X(M)
        The robber's options from (t, C, r, d, b), every one of which the cops must answer:
            1. Ordinary move to x.           Visible: x in GOOD_(t+1,d,b).
                                             Hidden round: some M covers all free neighbours of r.
            2. Black-ticket move (b >= 1, visible round only):
                                             some M covers all free neighbours of r, after (t+1,d,b-1).
            3. Double move (d >= 1, t < R), cops frozen on C, then they reply, after (t+2,d-1,b').
                a. second step visible:      every 2-step destination r2 is in GOOD.
                b. first step seen at r1, second step hidden (round t+1 hidden, or a black ticket):
                                             for every r1, some M covers all free neighbours of r1.
                c. both steps hidden (black tickets on whichever steps are visible):
                                             some M covers every 2-step destination.
        Spending a black ticket on a move that is hidden anyway is never better for the robber, so it is
        not generated. More tickets never help the cops, so WIN[t][d][b] is a subset of WIN[t][d-1][b]
        and WIN[t][d][b-1]; these are used to skip stations that are already lost.

    Pruning that does not change the answer: as in the beginner solver, a forward pass marks which cop
    sets and robber stations can occur at the start of each round. With double moves, the cops who move
    in round t may also be the ones from the start of round t-1 (they were frozen).

    Configuration: <graph> <k> [p]   (p is unused) plus optional environment variables.
    Station numbers are 1-based: station s is row s-1 of the graph file.
        SYB_ROBBER    robber start station          (default 82)
        SYB_COPS      cop start stations "a,b,c"    (default 41,46,124 for k=3, plus 142 for k=4)
        SYB_ROUNDS    number of rounds              (default 13)
        SYB_HIDDEN    hidden rounds "3,8,13"/"none" (default 3,8,13)
        SYB_DOUBLE    double-move tickets           (default 1)
        SYB_BLACK     black tickets                 (default 1)
        SYB_DEADLINE  the cops must capture by this round (default: the last round). The game itself,
                      and so when a double move is allowed, is unchanged
        SYB_THREADS   worker threads                (default: all hardware threads)
        SYB_TRACE     if set, write a perfect game to this JSON file (black tickets must be 0),
                      for util/scotlandyard_tickets_replay.py. With black tickets or 4 cops, use
                      util/scotlandyard_tickets_extractor.py instead
        SYB_SAVE      if set, save the full table of every round to this directory, and continue
                      from the rounds already saved there (see below)

    Saved tables (SYB_SAVE): info.txt describes the game, and round_<t>.bin holds WIN[t], written as
    soon as round t is solved. Each file is the tables (d,b) = (0,0), (0,1), .., (1,0), .. in a row.
    Each table has one 25-byte entry per cop set, in rank order (see rankCops); bit s of an entry is
    set if the cops win with the robber on station s+1. Only positions that can occur from the
    starting position are filled in; all others are 0. The cops' winning moves are not stored, since
    they follow from the next round's table (any move that covers the robber, see above).
    For 4 cops on the real board this is about 6 GB per round. A directory holding a different game
    is refused, never overwritten.

    Perfect-game trace (SYB_TRACE):
        "Perfect" means the cops capture as early as they can guarantee, and the robber delays that as
        long as he can. The game is re-solved with earlier and earlier capture deadlines R (the cops
        win only by capturing by round R; the game itself, and so when a double move is allowed, is
        unchanged) until the cops can no longer guarantee it. The cops then always pick a move that
        keeps a capture by the earliest deadline R guaranteed, and the robber always picks an option
        that avoids a capture by R-1. That is always possible, so the capture happens in round R. In a
        hidden move the robber picks his station after seeing which move the cops will make (their
        strategy is fixed and known), so he is never lucky, only well informed. Ties are broken by
        distance: the robber prefers single moves (saving the ticket) and stations far from the cops,
        and the cops prefer captures and moves that end close to where the robber can be.

    The intended graph is assets/matrices/scotlandyard-beginner.txt (taxi + bus, no underground).
*/

#include "Graph.h"
#include "AdjacencyList.h"
#include "PackedAdjMatrix.h"
#include "VertexBitField.h"
#include "Allocator.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

// GCC cannot see that k <= MAX_K (it is checked at load time), so it warns that fixed-size
// per-cop arrays might be overrun. They cannot be; silence that one false positive.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
#pragma GCC diagnostic ignored "-Wstringop-overflow"

namespace syt {

constexpr int MAX_K = 4;
constexpr int MAX_ROUNDS = 64;
constexpr int MAX_TICKETS = 4;
constexpr int MAX_VARIANTS = (MAX_TICKETS + 1) * (MAX_TICKETS + 1);

// A legal joint cop move: the rank of the resulting cop set and its stations (sorted)
struct CopMove {
    uint32_t rank;
    uint8_t stations[MAX_K];
};

// A station set as stored in the tables: 25 bytes (200 stations) instead of VertexBitField's 32
struct PackedStations {
    uint8_t bytes[25];

    PackedStations() : bytes{} {}
    PackedStations(const VertexBitField& field) { std::memcpy(bytes, field.words, sizeof(bytes)); }

    operator VertexBitField() const {
        VertexBitField field;
        std::memcpy(field.words, bytes, 24);
        field.words[3] = bytes[24];   // as a whole word: much faster than copying the single byte
        return field;
    }
    bool test(int s) const { return (bytes[s >> 3] >> (s & 7)) & 1; }
};
static_assert(sizeof(PackedStations) == 25, "table entries must be packed");

// ---------------------------------------------------------------------------------------------
// Configuration and global read-only state
// ---------------------------------------------------------------------------------------------

const char* filename = nullptr;
std::string graphStem;
int k = 0;
int N = 0;
int rounds = 13;                     // capture deadline of the game being solved
int gameRounds = 13;                 // length of the real game (a double move may start before its last round)
bool hidden[MAX_ROUNDS + 3] = {};
int doubleTickets = 1;
int blackTickets = 1;
int variants = 4;                    // (doubleTickets + 1) * (blackTickets + 1)
int threadCount = 1;

int robberStart = 0;                 // 0-based vertex
uint8_t copStart[MAX_K] = {};        // 0-based vertices, sorted

Allocator mem;
AdjacencyList adj;
PackedAdjMatrix adjMatrix;
VertexBitField everything;           // all N stations
VertexBitField neighbours[256];      // neighbours[s] = stations next to s

uint64_t choose[256][MAX_K + 1] = {};
uint64_t copSetCount = 0;

// Row t of copReach is a bit per cop set: can this set occur at the start of round t?
// Row rounds + 2 is scratch space for the forward pass
uint64_t* copReach = nullptr;
size_t reachWords = 0;
VertexBitField robberReach[MAX_ROUNDS + 3];

// Round layers x ticket counts x copSetCount. See tableIn(). Normally 3 layers (a double move reads
// two rounds ahead), or 2 for d = doubleTickets (only single moves lead there); a trace keeps every
// round, in two sets (two capture deadlines)
PackedStations* tables = nullptr;
PackedStations* tableSets[2] = {};
int layerCount = 3;
int lastLayerCount = 2;              // for d = doubleTickets
const char* tracePath = nullptr;
const char* savePath = nullptr;

// Diagnostics from the forward pass
std::atomic<uint64_t> blockedSets{0};
std::atomic<uint64_t> uncoveredSets{0};

std::string summary;   // the final result, also written by outputData()
bool copsWin = false;

// ---------------------------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------------------------

const char* env(const char* name) {
    const char* v = std::getenv(name);
    return (v && *v) ? v : nullptr;
}

// Parses "a,b,c" into integers. "none" gives an empty list
bool parseList(const std::string& s, std::vector<int>& out) {
    out.clear();
    if (s == "none") return true;
    std::stringstream in(s);
    std::string item;
    while (std::getline(in, item, ',')) {
        if (item.empty() || item.find_first_not_of("0123456789") != std::string::npos) return false;
        out.push_back(std::stoi(item));
    }
    return !out.empty();
}

inline int variantOf(int d, int b) { return d * (blackTickets + 1) + b; }

// Number of tables in a table set
inline size_t tableCount() {
    return size_t(layerCount * doubleTickets + lastLayerCount) * size_t(blackTickets + 1);
}

// WIN[t][d][b] of a table set, as one array indexed by cop set rank. The layers of the tables with
// d < doubleTickets come first, then those with d = doubleTickets
inline PackedStations* tableIn(PackedStations* set, int t, int d, int b) {
    const int row = d < doubleTickets ? (t % layerCount) * doubleTickets + d
                                      : layerCount * doubleTickets + t % lastLayerCount;
    return set + (size_t(row) * size_t(blackTickets + 1) + size_t(b)) * copSetCount;
}

inline PackedStations* table(int t, int d, int b) { return tableIn(tables, t, d, b); }

// Rank of a sorted set of k distinct stations among all k-subsets (combinatorial number system)
inline uint32_t rankCops(const uint8_t* c) {
    uint64_t r = 0;
    for (int i = 0; i < k; ++i) r += choose[c[i]][i + 1];
    return uint32_t(r);
}

inline uint64_t* reachRow(int round) {
    return copReach + size_t(round) * reachWords;
}

inline void markReachable(int round, uint32_t rank) {
    uint64_t* word = &reachRow(round)[rank >> 6];
    __atomic_fetch_or(word, uint64_t(1) << (rank & 63), __ATOMIC_RELAXED);
}

inline VertexBitField maskOf(const uint8_t* stations) {
    VertexBitField m;
    for (int i = 0; i < k; ++i) m.set(stations[i]);
    return m;
}

inline VertexBitField both(const VertexBitField& a, const VertexBitField& b) {
    return VertexBitField::binaryAndNot(a, VertexBitField::binaryAndNot(everything, b));
}

std::string stationList(const uint8_t* stations) {
    std::string s = "{";
    for (int i = 0; i < k; ++i) s += (i ? ", " : "") + std::to_string(stations[i] + 1);
    return s + "}";
}

std::string stationList(const VertexBitField& field) {
    uint8_t v[256];
    size_t count = 0;
    adjMatrix.extractVertices(field, v, 256, count);
    std::string s = "{";
    for (size_t i = 0; i < count; ++i) s += (i ? ", " : "") + std::to_string(v[i] + 1);
    return s + "}";
}

// Runs body(i) for i in [0, count) across all worker threads
template <class Body>
void parallelFor(uint64_t count, Body body) {
    std::atomic<uint64_t> next{0};
    const uint64_t chunk = 4096;
    auto worker = [&]() {
        for (;;) {
            const uint64_t begin = next.fetch_add(chunk);
            if (begin >= count) return;
            const uint64_t end = std::min(count, begin + chunk);
            for (uint64_t i = begin; i < end; ++i) body(i);
        }
    };
    std::vector<std::thread> pool;
    for (int t = 1; t < threadCount; ++t) pool.emplace_back(worker);
    worker();
    for (auto& t : pool) t.join();
}

// Visits every cop set (sorted stations + rank) whose bit is set in this row
template <class Body>
void forEachCopSet(const uint64_t* row, Body body) {
    parallelFor(reachWords, [&](uint64_t w) {
        uint64_t bits = row[w];
        while (bits) {
            const uint32_t rank = uint32_t(w * 64 + __builtin_ctzll(bits));
            bits &= bits - 1;

            // Unrank: largest c with choose[c][i+1] <= remaining, from the top cop down
            uint8_t c[MAX_K];
            uint64_t rest = rank;
            int v = N - 1;
            for (int i = k - 1; i >= 0; --i) {
                while (choose[v][i + 1] > rest) --v;
                c[i] = uint8_t(v);
                rest -= choose[v][i + 1];
                --v;
            }
            body(rank, c);
        }
    });
}

// ---------------------------------------------------------------------------------------------
// Cop move generation (identical to the beginner solver)
// ---------------------------------------------------------------------------------------------

/*
    Every cop picks a neighbour d[i]. The joint move is legal iff:
        - all d[i] are distinct (no two cops end on one station), and
        - there is an order to make the moves in. Cop i must wait for cop j when d[i] is the
          station j currently stands on. A cycle in these "waits for" links (a swap, a rotation)
          means no order works. Each cop waits for at most one other, so following the links
          from any cop either stops, or loops back.
    Different assignments can produce the same set of stations; duplicates are removed.
*/
int generateMoves(const uint8_t* c, std::vector<CopMove>& out) {
    out.clear();

    const uint8_t* options[MAX_K];
    int optionCount[MAX_K];
    for (int i = 0; i < k; ++i) {
        options[i] = adj.getEdges(c[i]);
        optionCount[i] = 0;
        while (options[i][optionCount[i]] != 255) optionCount[i]++;
    }

    int pick[MAX_K] = {};
    uint8_t d[MAX_K];

    while (true) {

        for (int i = 0; i < k; ++i) d[i] = options[i][pick[i]];

        bool legal = true;

        // Distinct destinations
        for (int i = 0; i < k && legal; ++i)
            for (int j = i + 1; j < k && legal; ++j)
                if (d[i] == d[j]) legal = false;

        // No cycle of cops waiting on each other
        int waitsFor[MAX_K];
        for (int i = 0; i < k; ++i) {
            waitsFor[i] = -1;
            for (int j = 0; j < k; ++j)
                if (j != i && d[i] == c[j]) waitsFor[i] = j;
        }
        for (int i = 0; i < k && legal; ++i) {
            int at = waitsFor[i];
            for (int steps = 0; steps < k && at != -1; ++steps) {
                if (at == i) { legal = false; break; }
                at = waitsFor[at];
            }
        }

        if (legal) {
            CopMove m;
            // Insertion sort: at most 4 stations
            for (int i = 0; i < k; ++i) {
                int j = i;
                while (j > 0 && m.stations[j - 1] > d[i]) { m.stations[j] = m.stations[j - 1]; --j; }
                m.stations[j] = d[i];
            }
            m.rank = rankCops(m.stations);
            out.push_back(m);
        }

        // Odometer step
        int p = k - 1;
        while (p >= 0 && ++pick[p] == optionCount[p]) { pick[p] = 0; p--; }
        if (p < 0) break;
    }

    std::sort(out.begin(), out.end(), [](const CopMove& a, const CopMove& b) { return a.rank < b.rank; });
    out.erase(std::unique(out.begin(), out.end(), [](const CopMove& a, const CopMove& b) { return a.rank == b.rank; }), out.end());
    return int(out.size());
}

// One scratch move list per thread. Deliberately never freed: under MinGW, destroying a thread_local
// object with a destructor when a std::thread exits intermittently corrupts the heap
std::vector<CopMove>& scratchMoves() {
    thread_local std::vector<CopMove>* moves = new std::vector<CopMove>();
    return *moves;
}

// The first cop move after which every station in cloud is a capture or a win (next may be null
// for "the game is over"), or null if there is none
const CopMove* coveringMove(const std::vector<CopMove>& moves, const PackedStations* next, const VertexBitField& cloud) {
    for (const CopMove& m : moves) {
        VertexBitField covered = maskOf(m.stations);
        if (next) covered = VertexBitField::binaryOr(covered, next[m.rank]);
        if (VertexBitField::isSubset(covered, cloud)) return &m;
    }
    return nullptr;
}

// ---------------------------------------------------------------------------------------------
// One round of the backwards pass
// ---------------------------------------------------------------------------------------------

// Fills WIN[t][*][*][C] for every cop set C reachable at round t, from WIN[t+1] and WIN[t+2]
void solveRound(int t) {

    // A double move may start in any round but the game's last. Past the capture deadline it is
    // simply an escape (those tables are empty)
    const bool canDouble = doubleTickets > 0 && t + 1 <= gameRounds;

    PackedStations* next1[MAX_VARIANTS];   // WIN[t+1][d][b], after a single move
    PackedStations* next2[MAX_VARIANTS];   // WIN[t+2][d][b], after a double move (d < doubleTickets only)
    for (int d = 0; d <= doubleTickets; ++d)
        for (int b = 0; b <= blackTickets; ++b) {
            next1[variantOf(d, b)] = table(t + 1, d, b);
            next2[variantOf(d, b)] = table(t + 2, d, b);
        }

    forEachCopSet(reachRow(t), [&](uint32_t rank, const uint8_t* c) {

        std::vector<CopMove>& moves = scratchMoves();
        generateMoves(c, moves);

        const VertexBitField copsNow = maskOf(c);
        const VertexBitField free = VertexBitField::binaryAndNot(everything, copsNow);
        const VertexBitField candidates = both(robberReach[t], free);

        // GOOD for every ticket count, one round ahead (single move) and two rounds ahead (double move)
        VertexBitField good1[MAX_VARIANTS];
        VertexBitField good2[MAX_VARIANTS];
        for (const CopMove& m : moves) {
            const VertexBitField mask = maskOf(m.stations);
            for (int v = 0; v < variants; ++v) {
                good1[v] = VertexBitField::binaryOr(good1[v], VertexBitField::binaryOr(mask, next1[v][m.rank]));
                // d - 1 < doubleTickets. Started in the deadline round, the cops' reply comes too late
                if (canDouble && t < rounds && v < variantOf(doubleTickets, 0))
                    good2[v] = VertexBitField::binaryOr(good2[v], VertexBitField::binaryOr(mask, next2[v][m.rank]));
            }
        }

        // Some cop move makes every station of cloud a capture or a win
        auto coverable = [&](const PackedStations* next, const VertexBitField& good, const VertexBitField& cloud) {
            if (cloud.none()) return true;   // the robber has no free station
            if (!VertexBitField::isSubset(good, cloud)) return false;   // even all moves together miss part of it
            return coveringMove(moves, next, cloud) != nullptr;
        };

        // The stations s of domain from which a hidden move (to any free neighbour) still loses for the robber
        auto hiddenWins = [&](const PackedStations* next, const VertexBitField& good, const VertexBitField& domain) {
            uint8_t stations[256];
            size_t count = 0;
            adjMatrix.extractVertices(domain, stations, 256, count);
            VertexBitField result;
            for (size_t i = 0; i < count; ++i)
                if (coverable(next, good, both(neighbours[stations[i]], free))) result.set(stations[i]);
            return result;
        };

        // The stations next to a station of bad (a robber there can step onto bad)
        auto nextTo = [&](const VertexBitField& bad) { return adjMatrix.expand(bad, false); };

        for (int d = 0; d <= doubleTickets; ++d) {
            for (int b = 0; b <= blackTickets; ++b) {

                const int v = variantOf(d, b);
                VertexBitField win = candidates;

                // More tickets never help the cops
                if (d > 0) win = both(win, table(t, d - 1, b)[rank]);
                if (b > 0) win = both(win, table(t, d, b - 1)[rank]);

                // 1. Ordinary visible move: every free neighbour must be in GOOD
                if (!hidden[t])
                    win = VertexBitField::binaryAndNot(win, nextTo(VertexBitField::binaryAndNot(free, good1[v])));

                // 3a. Double move with a visible second step: every 2-step destination must be in GOOD
                if (d > 0 && canDouble && !hidden[t + 1]) {
                    const int v2 = variantOf(d - 1, b);
                    const VertexBitField badFirstSteps = both(nextTo(VertexBitField::binaryAndNot(free, good2[v2])), free);
                    win = VertexBitField::binaryAndNot(win, nextTo(badFirstSteps));
                }

                // 1. Ordinary move in a hidden round
                if (hidden[t] && !win.none())
                    win = hiddenWins(next1[v], good1[v], win);

                // 2. Black-ticket move
                if (b > 0 && !hidden[t] && !win.none())
                    win = hiddenWins(next1[variantOf(d, b - 1)], good1[variantOf(d, b - 1)], win);

                if (d > 0 && canDouble) {

                    // 3b. First step seen, second hidden (by round t+1, or by a black ticket)
                    if (!hidden[t] && (hidden[t + 1] || b > 0) && !win.none()) {
                        const int v2 = variantOf(d - 1, hidden[t + 1] ? b : b - 1);
                        const VertexBitField firstSteps = both(nextTo(win), free);
                        const VertexBitField okFirstSteps = hiddenWins(next2[v2], good2[v2], firstSteps);
                        win = VertexBitField::binaryAndNot(win, nextTo(VertexBitField::binaryAndNot(free, okFirstSteps)));
                    }

                    // 3c. Both steps hidden: one black ticket for each step that would otherwise be seen
                    const int blackNeeded = int(!hidden[t]) + int(!hidden[t + 1]);
                    if (blackNeeded <= b && !win.none()) {
                        const int v2 = variantOf(d - 1, b - blackNeeded);
                        uint8_t robbers[256];
                        size_t robberCount = 0;
                        adjMatrix.extractVertices(win, robbers, 256, robberCount);
                        for (size_t i = 0; i < robberCount; ++i) {
                            const int r = robbers[i];
                            const VertexBitField cloud = both(nextTo(both(neighbours[r], free)), free);
                            if (!coverable(next2[v2], good2[v2], cloud)) win.reset(r);
                        }
                    }
                }

                table(t, d, b)[rank] = win;
            }
        }
    });
}

}  // namespace syt

using namespace syt;

// =============================================================================================
// 1. loadGraphFile
// =============================================================================================
bool loadGraphFile(const char* filename_param, int k_param, int p_param) {

    (void)p_param;
    filename = filename_param;
    graphStem = std::filesystem::path(filename_param).stem().string();
    k = k_param;

    if (k < 1 || k > MAX_K) {
        std::cerr << "Error: k must be 1.." << MAX_K << ".\n";
        return 1;
    }

    Graph g(filename);
    if (g.nodeCount <= 0) {
        std::cerr << "Error: Graph is empty or failed to load.\n";
        return 1;
    }
    if (g.nodeCount > 200) {
        std::cerr << "Error: graph exceeds the 200-vertex limit for PackedAdjMatrix.\n";
        return 1;
    }
    N = g.nodeCount;

    for (int u = 0; u < N; ++u) {
        if (g.getEdge(u, u)) {
            std::cerr << "Error: self edges are not allowed (no piece may stay in place).\n";
            return 1;
        }
        for (int v = u + 1; v < N; ++v) {
            if (g.getEdge(u, v) != g.getEdge(v, u)) {
                std::cerr << "Error: graph must be undirected.\n";
                return 1;
            }
            if (g.getEdge(u, v)) adjMatrix.addEdge(u, v);
        }
        everything.set(u);
    }
    for (int u = 0; u < N; ++u) {
        VertexBitField single;
        single.set(u);
        neighbours[u] = adjMatrix.expand(single, false);
    }

    adj.constructFrom(&g);
    for (int u = 0; u < N; ++u) {
        if (adj.getEdges(u)[0] == 255) {
            std::cerr << "Error: station " << u + 1 << " has no neighbours; every piece must be able to move.\n";
            return 1;
        }
    }
    mem.trackExternal("Graph Adj List", adj.getMemoryFootprint());
    mem.trackExternal("Packed Adj Matrix", sizeof(PackedAdjMatrix));

    // ---- configuration ----
    std::vector<int> list;

    robberStart = 82;
    if (env("SYB_ROBBER")) {
        if (!parseList(env("SYB_ROBBER"), list) || list.size() != 1) { std::cerr << "Error: bad SYB_ROBBER.\n"; return 1; }
        robberStart = list[0];
    }

    std::vector<int> cops = {41, 46, 124, 142};
    if (env("SYB_COPS")) {
        if (!parseList(env("SYB_COPS"), cops)) { std::cerr << "Error: bad SYB_COPS.\n"; return 1; }
        if (int(cops.size()) != k) { std::cerr << "Error: SYB_COPS must list exactly k stations.\n"; return 1; }
    } else if (k < 3) {
        std::cerr << "Error: the beginner rules define starts for 3 or 4 cops; set SYB_COPS for k=" << k << ".\n";
        return 1;
    } else {
        cops.resize(size_t(k));   // 3 cops: 41, 46, 124. 4 cops: also 142
    }

    if (env("SYB_ROUNDS")) {
        if (!parseList(env("SYB_ROUNDS"), list) || list.size() != 1 || list[0] < 1 || list[0] > MAX_ROUNDS) {
            std::cerr << "Error: SYB_ROUNDS must be 1.." << MAX_ROUNDS << ".\n";
            return 1;
        }
        rounds = list[0];
    }

    std::vector<int> hiddenRounds = {3, 8, 13};
    if (env("SYB_HIDDEN") && !parseList(env("SYB_HIDDEN"), hiddenRounds)) { std::cerr << "Error: bad SYB_HIDDEN.\n"; return 1; }
    for (int h : hiddenRounds) {
        if (h < 1 || h > MAX_ROUNDS) { std::cerr << "Error: hidden rounds must be 1.." << MAX_ROUNDS << ".\n"; return 1; }
        hidden[h] = true;
    }

    if (env("SYB_DOUBLE")) {
        if (!parseList(env("SYB_DOUBLE"), list) || list.size() != 1 || list[0] > MAX_TICKETS) {
            std::cerr << "Error: SYB_DOUBLE must be 0.." << MAX_TICKETS << ".\n";
            return 1;
        }
        doubleTickets = list[0];
    }
    if (env("SYB_BLACK")) {
        if (!parseList(env("SYB_BLACK"), list) || list.size() != 1 || list[0] > MAX_TICKETS) {
            std::cerr << "Error: SYB_BLACK must be 0.." << MAX_TICKETS << ".\n";
            return 1;
        }
        blackTickets = list[0];
    }
    variants = (doubleTickets + 1) * (blackTickets + 1);
    gameRounds = rounds;

    if (env("SYB_DEADLINE")) {
        if (!parseList(env("SYB_DEADLINE"), list) || list.size() != 1 || list[0] < 1 || list[0] > gameRounds) {
            std::cerr << "Error: SYB_DEADLINE must be 1.." << gameRounds << ".\n";
            return 1;
        }
        rounds = list[0];
    }

    tracePath = env("SYB_TRACE");
    if (tracePath && blackTickets > 0) {
        std::cerr << "Error: SYB_TRACE supports SYB_BLACK=0 only.\n";
        return 1;
    }

    savePath = env("SYB_SAVE");
    if (tracePath && (savePath || rounds < gameRounds)) {
        std::cerr << "Error: SYB_TRACE can't be used with SYB_SAVE or SYB_DEADLINE.\n";
        return 1;
    }

    threadCount = std::max(1, int(std::thread::hardware_concurrency()));
    if (env("SYB_THREADS")) {
        if (!parseList(env("SYB_THREADS"), list) || list.size() != 1 || list[0] < 1) { std::cerr << "Error: bad SYB_THREADS.\n"; return 1; }
        threadCount = list[0];
    }

    // ---- validate the starting position (convert 1-based stations to 0-based vertices) ----
    if (robberStart < 1 || robberStart > N) { std::cerr << "Error: robber start out of range.\n"; return 1; }
    robberStart -= 1;
    for (int i = 0; i < k; ++i) {
        if (cops[i] < 1 || cops[i] > N) { std::cerr << "Error: cop start out of range.\n"; return 1; }
        copStart[i] = uint8_t(cops[i] - 1);
    }
    std::sort(copStart, copStart + k);
    for (int i = 1; i < k; ++i)
        if (copStart[i] == copStart[i - 1]) { std::cerr << "Error: two cops may not share a start station.\n"; return 1; }
    for (int i = 0; i < k; ++i)
        if (copStart[i] == robberStart) { std::cerr << "Error: the robber may not start on a cop.\n"; return 1; }

    std::cout << "Scotland Yard beginner-rules solver, with double-move and black tickets\n"
              << "  graph        : " << graphStem << " (" << N << " stations, max degree " << adj.maxDegree << ")\n"
              << "  cops         : " << k << ", starting on " << stationList(copStart) << "\n"
              << "  robber       : starting on " << robberStart + 1 << "\n"
              << "  rounds       : " << gameRounds << " (robber moves first)\n"
              << "  deadline     : capture by round " << rounds << "\n"
              << "  hidden rounds: ";
    bool any = false;
    for (int t = 1; t <= gameRounds; ++t) if (hidden[t]) { std::cout << (any ? "," : "") << t; any = true; }
    std::cout << (any ? "" : "none") << "\n"
              << "  tickets      : " << doubleTickets << " double move, " << blackTickets << " black\n"
              << "  threads      : " << threadCount << "\n";

    return 0;
}

// =============================================================================================
// 2. buildAuxGraph  (no aux graph: cop set ranking, reachability bits, the round tables)
// =============================================================================================
bool buildAuxGraph() {

    for (int a = 0; a < 256; ++a) {
        choose[a][0] = 1;
        for (int b = 1; b <= MAX_K; ++b)
            choose[a][b] = (a == 0) ? 0 : choose[a - 1][b - 1] + choose[a - 1][b];
    }
    copSetCount = choose[N][k];
    reachWords = size_t((copSetCount + 63) / 64);

    std::cout << "  cop sets     : " << copSetCount << "\n";

    mem.requestAlloc<uint64_t>("Reachable cop sets (bit per set per round)", reachWords * size_t(rounds + 3), &copReach);
    if (tracePath) {
        layerCount = lastLayerCount = gameRounds + 3;
        mem.requestAlloc<PackedStations>("Round tables, deadline A (all rounds x ticket counts)", size_t(copSetCount) * tableCount(), &tableSets[0]);
        mem.requestAlloc<PackedStations>("Round tables, deadline B (all rounds x ticket counts)", size_t(copSetCount) * tableCount(), &tableSets[1]);
    } else {
        mem.requestAlloc<PackedStations>("Round tables (2-3 rounds x ticket counts)", size_t(copSetCount) * tableCount(), &tableSets[0]);
    }
    mem.allocate();
    tables = tableSets[0];

    if (!copReach || !tables || (tracePath && !tableSets[1])) {
        std::cerr << "Error: unable to allocate the round tables.\n";
        return 1;
    }

    std::fill(copReach, copReach + reachWords * size_t(rounds + 3), 0);
    return 0;
}

// =============================================================================================
// 3. initializeCaptures  (forward pass: which positions can occur at the start of each round)
// =============================================================================================
bool initializeCaptures() {

    auto t0 = std::chrono::steady_clock::now();

    robberReach[1].set(robberStart);
    markReachable(1, rankCops(copStart));

    uint64_t* movingRow = reachRow(rounds + 2);   // scratch

    for (int t = 1; t <= rounds; ++t) {

        robberReach[t + 1] = adjMatrix.expand(robberReach[t], false);

        // The cops who move in round t: those at the start of round t, or, if a double move started
        // in round t-1 and froze them, those at the start of round t-1
        const bool afterDouble = doubleTickets > 0 && t >= 2;
        for (size_t w = 0; w < reachWords; ++w)
            movingRow[w] = reachRow(t)[w] | (afterDouble ? reachRow(t - 1)[w] : 0);

        std::atomic<uint64_t> reachable{0};
        forEachCopSet(movingRow, [&](uint32_t, const uint8_t* c) {
            reachable.fetch_add(1, std::memory_order_relaxed);
            std::vector<CopMove>& moves = scratchMoves();
            if (generateMoves(c, moves) == 0) blockedSets.fetch_add(1, std::memory_order_relaxed);

            VertexBitField reachableStations;
            for (const CopMove& m : moves) {
                markReachable(t + 1, m.rank);
                reachableStations = VertexBitField::binaryOr(reachableStations, maskOf(m.stations));
            }

            // A free station next to a cop that no complete legal joint move lands on. If the robber
            // stood there, a real cop could still step onto him and end the game early, but this
            // solver (which treats a turn as one complete joint move) would not count that capture
            const VertexBitField copsNow = maskOf(c);
            const VertexBitField adjacent = VertexBitField::binaryAndNot(adjMatrix.expand(copsNow, false), copsNow);
            if (!VertexBitField::isSubset(reachableStations, adjacent)) uncoveredSets.fetch_add(1, std::memory_order_relaxed);
        });

        std::cout << "  round " << (t < 10 ? " " : "") << t << ": " << reachable.load() << " cop sets about to move" << std::endl;
    }

    std::cout << "  cop sets (any round) with NO legal joint move: " << blockedSets.load() << "\n"
              << "  cop sets (any round) where a cop could step onto a station that no complete joint move reaches: "
              << uncoveredSets.load() << "\n"
              << "  forward pass took "
              << std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() << " s\n";
    return 0;
}

// =============================================================================================
// 4. mainLoop  (backwards pass: WIN[rounds] down to WIN[1])
// =============================================================================================
void describeResult();
bool writeTrace();

std::filesystem::path savedRound(int t) {
    return std::filesystem::path(savePath) / ("round_" + std::to_string(t) + ".bin");
}

// Describes the saved game in info.txt, or checks that the directory already holds this same game.
// Called before solving, so that an unusable directory fails right away
bool prepareSave() {

    std::ostringstream info;
    info << "graph " << graphStem << "\nstations " << N << "\ncops " << k << "\ncopSets " << copSetCount
         << "\ncopStart " << stationList(copStart) << "\nrobberStart " << robberStart + 1
         << "\nrounds " << gameRounds << "\nhiddenRounds";
    for (int t = 1; t <= gameRounds; ++t) if (hidden[t]) info << " " << t;
    info << "\ndoubleTickets " << doubleTickets << "\nblackTickets " << blackTickets
         << "\nentryBytes " << sizeof(PackedStations) << "\n";
    if (rounds < gameRounds) info << "deadline " << rounds << "\n";

    std::error_code ec;
    std::filesystem::create_directories(savePath, ec);
    const std::filesystem::path path = std::filesystem::path(savePath) / "info.txt";

    if (std::filesystem::exists(path, ec)) {
        std::ifstream old(path);
        std::ostringstream content;
        content << old.rdbuf();
        if (content.str() == info.str()) return 0;
        std::cerr << "Error: " << savePath << " holds the tables of a different game.\n";
        return 1;
    }

    std::ofstream file(path);
    file << info.str();
    file.close();
    if (!file) {
        std::cerr << "Error: could not write to " << savePath << "\n";
        return 1;
    }
    return 0;
}

// Calls body(data, bytes) for WIN[t] in pieces of at most 64 MB, for all ticket counts in order
template <class Body>
void forEachPiece(int t, Body body) {
    const size_t bytes = size_t(copSetCount) * sizeof(PackedStations);
    const size_t piece = size_t(64) << 20;
    for (int d = 0; d <= doubleTickets; ++d)
        for (int b = 0; b <= blackTickets; ++b)
            for (size_t at = 0; at < bytes; at += piece)
                body(reinterpret_cast<char*>(table(t, d, b)) + at, std::streamsize(std::min(piece, bytes - at)));
}

// Writes WIN[t]. The file only gets its real name once complete, so an interrupted write is never
// mistaken for a savepoint. A failure is reported but does not stop the solve
void saveRound(int t) {

    const std::filesystem::path partial = savedRound(t).string() + ".partial";
    std::ofstream file(partial, std::ios::binary);
    forEachPiece(t, [&](const char* data, std::streamsize bytes) { file.write(data, bytes); });
    file.close();

    std::error_code ec;
    if (file) std::filesystem::rename(partial, savedRound(t), ec);
    if (!file || ec) std::cerr << "WARNING: could not save round " << t << "; continuing without it" << std::endl;
}

// Loads the latest savepoint: the earliest round saved together with the two rounds after it.
// Returns the next round to solve, or -1 on error
int loadSavepoint(int R) {

    std::error_code ec;
    auto saved = [&](int t) { return t > R || std::filesystem::exists(savedRound(t), ec); };
    int s = 1;
    while (s <= R && !(saved(s) && saved(s + 1) && saved(s + 2))) ++s;
    if (s > R) return R;

    // Latest round first: where layers are shared, the earlier round must win
    for (int t = std::min(s + 2, R); t >= s; --t) {
        std::ifstream file(savedRound(t), std::ios::binary);
        forEachPiece(t, [&](char* data, std::streamsize bytes) { file.read(data, bytes); });
        if (!file) {
            std::cerr << "Error: could not read " << savedRound(t).string() << "\n";
            return -1;
        }
    }
    std::cout << "  continuing from saved round " << s << std::endl;
    return s - 1;
}

// Solves the game with capture deadline R into the current table set. Returns whether the cops win
bool solveGame(int R, bool verbose) {

    rounds = R;
    int firstRound = R;

    // After the deadline the robber has survived: WIN[R + 1] is empty, and so is WIN[R + 2], which a
    // double move starting in round R reads when the real game is longer than R
    for (int extra = 1; extra <= 2 && R + extra <= gameRounds + 1; ++extra)
        for (int d = 0; d <= doubleTickets; ++d)
            for (int b = 0; b <= blackTickets; ++b)
                std::fill(table(R + extra, d, b), table(R + extra, d, b) + copSetCount, PackedStations());

    if (savePath) {
        firstRound = loadSavepoint(R);
        if (firstRound < 0) std::exit(1);
    }

    for (int t = firstRound; t >= 1; --t) {
        auto t0 = std::chrono::steady_clock::now();
        if (savePath)   // positions that can't occur are never written, and would keep an older round's data
            for (int d = 0; d <= doubleTickets; ++d)
                for (int b = 0; b <= blackTickets; ++b)
                    std::fill(table(t, d, b), table(t, d, b) + copSetCount, PackedStations());
        solveRound(t);
        if (savePath) saveRound(t);
        if (verbose)
            std::cout << "  round " << (t < 10 ? " " : "") << t << (hidden[t] ? " (hidden)" : "         ")
                      << " done in " << std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() << " s" << std::endl;
    }

    return table(1, doubleTickets, blackTickets)[rankCops(copStart)].test(robberStart);
}

bool mainLoop() {

    if (savePath && prepareSave()) return 1;

    std::cout << "Solving rounds backwards...\n";
    solveGame(rounds, true);
    describeResult();

    if (tracePath) {
        if (!copsWin) std::cout << "No trace: the cops cannot guarantee a capture.\n";
        else if (writeTrace()) return 1;
    }
    return 0;
}

// =============================================================================================
// 5. findFinalResult
// =============================================================================================
bool findFinalResult() {
    std::cout << "\n--- FINAL VERDICT ---\n" << summary;
    mem.print();
    return 0;
}

// Builds the verdict and the first-round explanation from the full game's tables
void describeResult() {

    const uint32_t startRank = rankCops(copStart);
    const VertexBitField copsNow = maskOf(copStart);
    const VertexBitField free = VertexBitField::binaryAndNot(everything, copsNow);
    copsWin = table(1, doubleTickets, blackTickets)[startRank].test(robberStart);

    std::ostringstream out;
    out << "RESULT: " << (copsWin ? "WIN" : "LOSS") << ". " << k << " cops starting on " << stationList(copStart)
        << ", robber starting on " << robberStart + 1 << ", " << gameRounds << " rounds, "
        << (rounds < gameRounds ? "capture by round " + std::to_string(rounds) + ", " : "")
        << doubleTickets << " double move, " << blackTickets << " black: "
        << (copsWin ? "the cops can guarantee a capture.\n" : "the robber can always escape.\n");

    out << "  with fewer robber tickets:\n";
    for (int d = 0; d <= doubleTickets; ++d)
        for (int b = 0; b <= blackTickets; ++b)
            out << "    " << d << " double, " << b << " black: "
                << (table(1, d, b)[startRank].test(robberStart) ? "WIN" : "LOSS") << "\n";

    // Explain the robber's first-round options. Round 2 and 3 tables are still in memory
    std::vector<CopMove>& moves = scratchMoves();
    generateMoves(copStart, moves);
    const int D = doubleTickets, B = blackTickets;
    auto after1 = [&](int d, int b) -> const PackedStations* { return rounds >= 2 ? table(2, d, b) : nullptr; };
    auto after2 = [&](int d, int b) -> const PackedStations* { return rounds >= 3 ? table(3, d, b) : nullptr; };
    auto verdict = [&](const PackedStations* next, const VertexBitField& cloud) {
        if (cloud.none()) return std::string("the robber cannot move; cops win");
        const CopMove* m = coveringMove(moves, next, cloud);
        return m ? "cops win by moving to " + stationList(m->stations) : std::string("NO cop move wins (robber escapes this way)");
    };

    const VertexBitField firstSteps = VertexBitField::binaryAndNot(neighbours[robberStart], copsNow);
    uint8_t steps[256];
    size_t stepCount = 0;
    adjMatrix.extractVertices(firstSteps, steps, 256, stepCount);

    out << "  robber's first-round options (with all his tickets):\n";
    if (hidden[1]) {
        out << "    hidden move to one of " << stationList(firstSteps) << ": " << verdict(after1(D, B), firstSteps) << "\n";
    } else {
        for (size_t i = 0; i < stepCount; ++i) {
            VertexBitField single;
            single.set(steps[i]);
            out << "    move to " << steps[i] + 1 << ": " << verdict(after1(D, B), single) << "\n";
        }
        if (B > 0)
            out << "    black-ticket move to one of " << stationList(firstSteps) << ": " << verdict(after1(D, B - 1), firstSteps) << "\n";
    }

    if (D > 0 && rounds >= 2) {
        const VertexBitField secondSteps = both(adjMatrix.expand(firstSteps, false), free);
        if (!hidden[2]) {
            uint8_t ends[256];
            size_t endCount = 0;
            adjMatrix.extractVertices(secondSteps, ends, 256, endCount);
            for (size_t i = 0; i < endCount; ++i) {
                VertexBitField single;
                single.set(ends[i]);
                out << "    double move ending on " << ends[i] + 1 << ": " << verdict(after2(D - 1, B), single) << "\n";
            }
        }
        if (!hidden[1] && (hidden[2] || B > 0)) {
            const int b2 = hidden[2] ? B : B - 1;
            for (size_t i = 0; i < stepCount; ++i)
                out << "    double move via " << steps[i] + 1 << ", second step hidden"
                    << (hidden[2] ? "" : " (black ticket)") << ": "
                    << verdict(after2(D - 1, b2), both(neighbours[steps[i]], free)) << "\n";
        }
        const int blackNeeded = int(!hidden[1]) + int(!hidden[2]);
        if (blackNeeded <= B)
            out << "    double move with both steps hidden, ending on one of " << stationList(secondSteps) << ": "
                << verdict(after2(D - 1, B - blackNeeded), secondSteps) << "\n";
    }

    summary = out.str();
}

// ---------------------------------------------------------------------------------------------
// Perfect-game trace (see the top of the file)
// ---------------------------------------------------------------------------------------------

uint8_t dist[256][256];   // shortest path lengths between stations

void computeDistances() {
    for (int s = 0; s < N; ++s) {
        std::fill(dist[s], dist[s] + N, uint8_t(255));
        std::vector<int> queue = {s};
        dist[s][s] = 0;
        for (size_t i = 0; i < queue.size(); ++i) {
            const int u = queue[i];
            for (const uint8_t* e = adj.getEdges(u); *e != 255; ++e)
                if (dist[s][*e] == 255) { dist[s][*e] = uint8_t(dist[s][u] + 1); queue.push_back(*e); }
        }
    }
}

int distanceToCops(int x, const uint8_t* c) {
    int best = 255;
    for (int i = 0; i < k; ++i) best = std::min(best, int(dist[c[i]][x]));
    return best;
}

std::string jsonStations(const uint8_t* c) {
    std::string s = "[";
    for (int i = 0; i < k; ++i) s += (i ? ", " : "") + std::to_string(c[i] + 1);
    return s + "]";
}

std::string jsonStations(const std::vector<int>& v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); ++i) s += (i ? ", " : "") + std::to_string(v[i] + 1);
    return s + "]";
}

std::vector<int> stationsOf(const VertexBitField& field) {
    uint8_t v[256];
    size_t count = 0;
    adjMatrix.extractVertices(field, v, 256, count);
    return std::vector<int>(v, v + count);
}

bool writeTrace() {

    // 1. The earliest deadline the cops can guarantee: keep lowering it until they can't
    int cur = 0;   // tableSets[cur] holds the game with deadline R
    int R = gameRounds;
    bool robberHasGuide = false;
    while (R > 1) {
        tables = tableSets[1 - cur];
        std::cout << "Trace: can the cops guarantee a capture by round " << R - 1 << "? " << std::flush;
        const bool win = solveGame(R - 1, false);
        std::cout << (win ? "yes" : "no") << std::endl;
        if (!win) { robberHasGuide = true; break; }
        cur = 1 - cur;
        --R;
    }
    const int copDeadline = R;
    const int robberDeadline = R - 1;
    PackedStations* copGuide = tableSets[cur];
    PackedStations* robberGuide = robberHasGuide ? tableSets[1 - cur] : nullptr;

    computeDistances();

    // x is caught by move m, or the cops still win by the deadline after it
    auto covered = [&](PackedStations* set, int deadline, int nextT, int nextD, const CopMove& m, int x) {
        for (int i = 0; i < k; ++i) if (m.stations[i] == x) return nextT - 1 <= deadline;
        return set && nextT <= deadline && tableIn(set, nextT, nextD, 0)[m.rank].test(x);
    };

    // One thing the robber can do, as the cops will see it
    struct Option {
        bool isDouble;
        int via;                 // first step of a double move if the cops see it, else -1
        VertexBitField cloud;    // where the cops know he can be (one station if they see it)
        bool seen;               // the cops see where he ends up
        int nextT, nextD;
        int score;               // for tie-breaks: distance from the cops
    };

    std::ostringstream steps;
    bool firstStep = true;
    auto addStep = [&](const std::string& json) { steps << (firstStep ? "\n    " : ",\n    ") << json; firstStep = false; };

    uint8_t c[MAX_K];
    std::copy(copStart, copStart + k, c);
    int r = robberStart, t = 1, d = doubleTickets;
    std::string result = "\"robber survives\"";
    std::vector<CopMove> moves;

    std::cout << "Perfect game (capture by round " << copDeadline << "):\n";

    while (t <= gameRounds) {

        const VertexBitField copsNow = maskOf(c);
        const VertexBitField free = VertexBitField::binaryAndNot(everything, copsNow);
        const VertexBitField firstSteps = both(neighbours[r], free);
        generateMoves(c, moves);

        if (firstSteps.none()) {
            addStep("{\"type\": \"stuck\", \"round\": " + std::to_string(t) + ", \"robber\": " + std::to_string(r + 1) + "}");
            result = "\"cops win: the robber cannot move\"";
            break;
        }

        // ---- the robber's options ----
        std::vector<Option> options;
        if (hidden[t]) {
            int score = 0;
            for (int x : stationsOf(firstSteps)) score = std::max(score, distanceToCops(x, c));
            options.push_back({false, -1, firstSteps, false, t + 1, d, score});
        } else {
            for (int x : stationsOf(firstSteps)) {
                VertexBitField one;
                one.set(x);
                options.push_back({false, -1, one, true, t + 1, d, distanceToCops(x, c)});
            }
        }
        if (d > 0 && t + 1 <= gameRounds) {
            const bool h1 = hidden[t], h2 = hidden[t + 1];
            if (!h2) {
                for (int x : stationsOf(both(adjMatrix.expand(firstSteps, false), free))) {
                    VertexBitField one;
                    one.set(x);
                    options.push_back({true, -1, one, true, t + 2, d - 1, distanceToCops(x, c)});
                }
            } else if (!h1) {
                for (int via : stationsOf(firstSteps)) {
                    const VertexBitField cloud = both(neighbours[via], free);
                    int score = 0;
                    for (int x : stationsOf(cloud)) score = std::max(score, distanceToCops(x, c));
                    options.push_back({true, via, cloud, false, t + 2, d - 1, score});
                }
            } else {
                const VertexBitField cloud = both(adjMatrix.expand(firstSteps, false), free);
                int score = 0;
                for (int x : stationsOf(cloud)) score = std::max(score, distanceToCops(x, c));
                options.push_back({true, -1, cloud, false, t + 2, d - 1, score});
            }
        }

        // An option escapes the earlier deadline if every cop move leaves some station in it uncovered
        auto escapes = [&](const Option& o) {
            for (const CopMove& m : moves) {
                bool someEscape = false;
                for (int x : stationsOf(o.cloud))
                    if (!covered(robberGuide, robberDeadline, o.nextT, o.nextD, m, x)) { someEscape = true; break; }
                if (!someEscape) return false;
            }
            return true;
        };

        // Prefer escaping options, then single moves (saving the ticket), then distance from the cops
        const Option* chosen = nullptr;
        bool chosenEscapes = false;
        for (const Option& o : options) {
            const bool e = escapes(o);
            if (!chosen || std::make_tuple(e, !o.isDouble, o.score) > std::make_tuple(chosenEscapes, !chosen->isDouble, chosen->score)) {
                chosen = &o;
                chosenEscapes = e;
            }
        }
        const Option o = *chosen;

        // ---- the cops' reply: keep the capture by copDeadline guaranteed ----
        const CopMove* reply = nullptr;
        int replyScore = 0;
        for (const CopMove& m : moves) {
            bool valid = true;
            for (int x : stationsOf(o.cloud))
                if (!covered(copGuide, copDeadline, o.nextT, o.nextD, m, x)) { valid = false; break; }
            if (!valid) continue;
            int score = 0;
            for (int i = 0; i < k; ++i) {
                int nearest = 255;
                for (int x : stationsOf(o.cloud)) nearest = std::min(nearest, int(dist[m.stations[i]][x]));
                score += nearest;
            }
            if (o.seen && covered(nullptr, 0, 0, 0, m, stationsOf(o.cloud)[0])) score = -1;   // a capture
            if (!reply || score < replyScore) { reply = &m; replyScore = score; }
        }
        if (!reply) {
            std::cerr << "Error: the cops have no move that keeps the capture guaranteed (round " << t << ").\n";
            return 1;
        }

        // ---- where the robber actually ends up: escape the cops' actual move if he can, far from it ----
        int x = -1, xScore = -1;
        for (int candidate : stationsOf(o.cloud)) {
            const int score = (covered(robberGuide, robberDeadline, o.nextT, o.nextD, *reply, candidate) ? 0 : 1000)
                            + (covered(nullptr, 0, 0, 0, *reply, candidate) ? 0 : 500)
                            + distanceToCops(candidate, reply->stations);
            if (score > xScore) { x = candidate; xScore = score; }
        }
        std::vector<int> path = {r};
        if (o.isDouble) {
            int via = o.via;
            if (via < 0)
                for (int s : stationsOf(firstSteps)) if (neighbours[s].test(x)) { via = s; break; }
            path.push_back(via);
        }
        path.push_back(x);

        // ---- record ----
        std::string hiddenFlags = std::string("[") + (hidden[t] ? "true" : "false");
        std::string roundList = "[" + std::to_string(t);
        if (o.isDouble) { hiddenFlags += hidden[t + 1] ? ", true" : ", false"; roundList += ", " + std::to_string(t + 1); }
        hiddenFlags += "]";
        roundList += "]";

        addStep("{\"type\": \"robber\", \"rounds\": " + roundList + ", \"path\": " + jsonStations(path) +
                ", \"hidden\": " + hiddenFlags + ", \"doubleMove\": " + (o.isDouble ? "true" : "false") +
                ", \"doubleLeft\": " + std::to_string(o.nextD) +
                ", \"cloud\": " + (o.seen ? std::string("null") : jsonStations(stationsOf(o.cloud))) + "}");

        const int copRound = o.nextT - 1;
        const bool capture = covered(nullptr, 0, 0, 0, *reply, x);
        addStep("{\"type\": \"cops\", \"round\": " + std::to_string(copRound) + ", \"from\": " + jsonStations(c) +
                ", \"to\": " + jsonStations(reply->stations) + ", \"blind\": " + (o.seen ? "false" : "true") +
                ", \"capture\": " + (capture ? "true" : "false") + "}");

        std::cout << "  round " << roundList << ": robber " << (o.isDouble ? "DOUBLE " : "") << jsonStations(path)
                  << (o.seen ? "" : " (hidden)") << ", cops " << jsonStations(c) << " -> " << jsonStations(reply->stations)
                  << (capture ? "  CAPTURE" : "") << "\n";

        std::copy(reply->stations, reply->stations + k, c);
        r = x;
        t = o.nextT;
        d = o.nextD;
        if (capture) { result = "\"cops capture the robber in round " + std::to_string(copRound) + "\""; break; }
    }

    std::string hiddenRounds = "[";
    for (int h = 1; h <= gameRounds; ++h) if (hidden[h]) hiddenRounds += (hiddenRounds.size() > 1 ? ", " : "") + std::to_string(h);
    hiddenRounds += "]";

    std::ofstream file(tracePath);
    file << "{\n"
         << "  \"graph\": \"" << graphStem << "\",\n"
         << "  \"rounds\": " << gameRounds << ",\n"
         << "  \"hiddenRounds\": " << hiddenRounds << ",\n"
         << "  \"doubleTickets\": " << doubleTickets << ",\n"
         << "  \"blackTickets\": " << blackTickets << ",\n"
         << "  \"copStart\": " << jsonStations(copStart) << ",\n"
         << "  \"robberStart\": " << robberStart + 1 << ",\n"
         << "  \"captureDeadline\": " << copDeadline << ",\n"
         << "  \"result\": " << result << ",\n"
         << "  \"steps\": [" << steps.str() << "\n  ]\n"
         << "}\n";
    if (!file) {
        std::cerr << "Error: could not write " << tracePath << "\n";
        return 1;
    }
    std::cout << "Trace written to " << tracePath << "\n";
    return 0;
}

// =============================================================================================
// 6. outputData
// =============================================================================================
bool outputData() {

    const std::filesystem::path path = std::filesystem::path("cache") /
        ("k_cops_scotlandyard_beginner_tickets__" + graphStem + "__" + std::to_string(k) + "-cops__" +
         std::to_string(doubleTickets) + "-double__" + std::to_string(blackTickets) + "-black__" +
         (rounds < gameRounds ? "by-round-" + std::to_string(rounds) + "__" : "") + "result.txt");

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream file(path);
    file << summary;
    if (!file) {
        std::cerr << "Error: could not write " << path.string() << "\n";
        return 1;
    }

    std::cout << "Result written to " << path.string() << "\n";
    return 0;
}

#pragma GCC diagnostic pop
