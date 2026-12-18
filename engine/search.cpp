#include "search.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

#include "coords.hpp"
#include "pruning.hpp"
#include "validator.hpp"

namespace cube {

namespace {

using Clock = std::chrono::steady_clock;

constexpr int kMaxPhase2Depth = 18;
constexpr double kHardCapMs = 30000.0;  // safety net while no solution exists yet

double g_initMs = -1.0;

class Searcher {
public:
    Searcher(const CubieCube& start, int budgetMs)
        : start_(start), budgetMs_(budgetMs), t0_(Clock::now()) {}

    SolveResult run() {
        SolveResult r;
        const int tw = twistCoord(start_), fl = flipCoord(start_), sl = sliceCoord(start_);

        for (int d1 = 0; !stop_; ++d1) {
            if (bestLen_ >= 0 && d1 >= bestLen_) break;  // cannot beat the best (needs d1 + d2 < best)
            if (heuristic1(tw, fl, sl) > d1) continue;
            d1Target_ = d1;
            phase1(tw, fl, sl, d1, -1);
        }

        r.nodesSearched = nodes_;
        r.solveMs = elapsedMs();
        if (bestLen_ < 0) {
            r.error = "No solution found within the hard time limit.";
            return r;
        }
        r.ok = true;
        r.moveCount = bestLen_;
        r.phase1Moves = bestD1_;
        r.phase2Moves = bestD2_;
        std::vector<Move> seq(best_, best_ + bestLen_);
        r.solution = formatSequence(seq);
        return r;
    }

private:
    double elapsedMs() const {
        return std::chrono::duration<double, std::milli>(Clock::now() - t0_).count();
    }

    bool timeUp() const {
        double ms = elapsedMs();
        return bestLen_ < 0 ? ms > kHardCapMs : ms > static_cast<double>(budgetMs_);
    }

    static int heuristic1(int tw, int fl, int sl) {
        return std::max(pruneGet(gPrune.twistSlice, static_cast<std::size_t>(tw) * kSliceCount + static_cast<std::size_t>(sl)),
                        pruneGet(gPrune.flipSlice, static_cast<std::size_t>(fl) * kSliceCount + static_cast<std::size_t>(sl)));
    }

    static int heuristic2(int cp, int ud, int se) {
        return std::max(pruneGet(gPrune.cpSliceEp, static_cast<std::size_t>(cp) * kSliceEpCount + static_cast<std::size_t>(se)),
                        pruneGet(gPrune.udEpSliceEp, static_cast<std::size_t>(ud) * kSliceEpCount + static_cast<std::size_t>(se)));
    }

    // Returns true when the whole search must stop.
    bool phase1(int tw, int fl, int sl, int n, int lastFace) {
        if ((++nodes_ & 1023) == 0 && timeUp()) { stop_ = true; return true; }
        if (n == 0) {
            if (tw == 0 && fl == 0 && sl == 0) return tryPhase2();
            return false;
        }
        const int depth = d1Target_ - n;
        for (int m = 0; m < kNumMoves; ++m) {
            const int face = m / 3;
            if (!canFollow(lastFace, face)) continue;
            const int nt = twistMove(tw, m), nf = flipMove(fl, m), ns = sliceMove(sl, m);
            if (heuristic1(nt, nf, ns) > n - 1) continue;
            path1_[depth] = static_cast<Move>(m);
            if (phase1(nt, nf, ns, n - 1, face)) return true;
        }
        return false;
    }

    // Called when Phase 1 reached G1 with exactly d1Target_ moves. Returns true to abort the iteration.
    bool tryPhase2() {
        const int d1 = d1Target_;
        // If the last Phase 1 move is itself a G1 move, a shorter Phase 1 already covers this line.
        if (d1 > 0 && isPhase2Move(path1_[d1 - 1])) return false;

        const int maxD2 = std::min(kMaxPhase2Depth, bestLen_ < 0 ? kMaxPhase2Depth : bestLen_ - d1 - 1);
        if (maxD2 < 0) return true;  // best solution shrank: nothing at this depth can improve it

        CubieCube c = start_;
        for (int i = 0; i < d1; ++i) c.apply(path1_[i]);  // exact (cp, udEp, sliceEp) at the G1 boundary
        const int cp = cpCoord(c), ud = udEpCoord(c), se = sliceEpCoord(c);
        const int lastFace = d1 > 0 ? static_cast<int>(faceOf(path1_[d1 - 1])) : -1;

        for (int d2 = heuristic2(cp, ud, se); d2 <= maxD2; ++d2) {
            if (phase2(cp, ud, se, d2, d2, lastFace)) {
                bestLen_ = d1 + d2;
                bestD1_ = d1;
                bestD2_ = d2;
                for (int i = 0; i < d1; ++i) best_[i] = path1_[i];
                for (int i = 0; i < d2; ++i) best_[d1 + i] = path2_[i];
                return false;  // keep looking for something shorter (the bound is now tighter)
            }
            if (stop_) return true;
        }
        return false;
    }

    bool phase2(int cp, int ud, int se, int n, int total, int lastFace) {
        if ((++nodes_ & 1023) == 0 && bestLen_ >= 0 && timeUp()) { stop_ = true; return false; }
        if (n == 0) return cp == 0 && ud == 0 && se == 0;
        const int depth = total - n;
        for (int j = 0; j < kNumPhase2Moves; ++j) {
            const Move m = kPhase2Moves[static_cast<std::size_t>(j)];
            const int face = static_cast<int>(faceOf(m));
            if (!canFollow(lastFace, face)) continue;
            const int ncp = cpMove(cp, j), nud = udEpMove(ud, j), nse = sliceEpMove(se, j);
            if (heuristic2(ncp, nud, nse) > n - 1) continue;
            path2_[depth] = m;
            if (phase2(ncp, nud, nse, n - 1, total, face)) return true;
            if (stop_) return false;
        }
        return false;
    }

    CubieCube start_;
    int budgetMs_;
    Clock::time_point t0_;
    std::uint64_t nodes_ = 0;
    bool stop_ = false;
    int d1Target_ = 0;
    Move path1_[32] = {};
    Move path2_[32] = {};
    Move best_[64] = {};
    int bestLen_ = -1, bestD1_ = 0, bestD2_ = 0;
};

}  // namespace

std::string SolveResult::toJson() const {
    if (!ok) return "{\"ok\":false,\"error\":\"" + jsonEscape(error) + "\"}";
    char tail[160];
    std::snprintf(tail, sizeof tail, ",\"moveCount\":%d,\"phase1Moves\":%d,\"phase2Moves\":%d,\"solveMs\":%.3f,\"nodesSearched\":%llu}",
                  moveCount, phase1Moves, phase2Moves, solveMs, static_cast<unsigned long long>(nodesSearched));
    return "{\"ok\":true,\"solution\":\"" + jsonEscape(solution) + "\"" + tail;
}

double initEngine() {
    if (g_initMs >= 0.0) return g_initMs;
    auto t0 = Clock::now();
    initMoveTables();
    initPruning();
    g_initMs = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
    return g_initMs;
}

SolveResult solveCube(const CubieCube& cube, int budgetMs) {
    initEngine();
    auto t0 = Clock::now();
    SolveResult r;
    if (cube.isSolved()) {
        r.ok = true;
        r.solveMs = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
        return r;
    }
    Searcher s(cube, budgetMs);
    return s.run();
}

SolveResult solveFacelets(const std::string& facelets, int budgetMs) {
    auto t0 = Clock::now();
    CubieCube cube;
    ValidationResult v = validateFacelets(facelets, &cube);
    if (!v.ok) {
        SolveResult r;
        r.error = v.error;
        r.solveMs = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
        return r;
    }
    return solveCube(cube, budgetMs);
}

}  // namespace cube
