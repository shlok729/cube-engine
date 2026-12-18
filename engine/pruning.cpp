#include "pruning.hpp"

#include <stdexcept>
#include <string>

namespace cube {

PruningTables gPrune;

std::size_t PruningTables::bytes() const {
    return twistSlice.size() + flipSlice.size() + cpSliceEp.size() + udEpSliceEp.size();
}

namespace {

constexpr int kUnvisited = 0xF;

inline void pruneSet(std::vector<std::uint8_t>& t, std::size_t i, int v) {
    std::size_t b = i >> 1;
    int shift = static_cast<int>(i & 1) * 4;
    t[b] = static_cast<std::uint8_t>((t[b] & ~(0xF << shift)) | (v << shift));
}

// Layered BFS from state 0. `next(i, m)` returns the successor index of state i under move m.
template <class Next>
std::vector<std::uint8_t> bfs(std::size_t n, int nMoves, const char* name, Next next) {
    std::vector<std::uint8_t> t((n + 1) / 2, 0xFF);  // every nibble = unvisited
    pruneSet(t, 0, 0);
    std::size_t visited = 1;
    for (int d = 0; visited < n; ++d) {
        if (d + 1 >= kUnvisited)
            throw std::runtime_error(std::string("pruning table ") + name + " exceeds 4-bit depth");
        std::size_t added = 0;
        for (std::size_t i = 0; i < n; ++i) {
            if (pruneGet(t, i) != d) continue;
            for (int m = 0; m < nMoves; ++m) {
                std::size_t j = next(i, m);
                if (pruneGet(t, j) == kUnvisited) {
                    pruneSet(t, j, d + 1);
                    ++added;
                }
            }
        }
        if (added == 0)
            throw std::runtime_error(std::string("pruning table ") + name + " is not fully reachable");
        visited += added;
    }
    return t;
}

}  // namespace

void initPruning() {
    if (!gPrune.twistSlice.empty()) return;

    gPrune.twistSlice = bfs(static_cast<std::size_t>(kTwistCount) * kSliceCount, kNumMoves, "twist x slice",
        [](std::size_t i, int m) {
            int t = static_cast<int>(i / kSliceCount), s = static_cast<int>(i % kSliceCount);
            return static_cast<std::size_t>(twistMove(t, m)) * kSliceCount + static_cast<std::size_t>(sliceMove(s, m));
        });
    gPrune.flipSlice = bfs(static_cast<std::size_t>(kFlipCount) * kSliceCount, kNumMoves, "flip x slice",
        [](std::size_t i, int m) {
            int f = static_cast<int>(i / kSliceCount), s = static_cast<int>(i % kSliceCount);
            return static_cast<std::size_t>(flipMove(f, m)) * kSliceCount + static_cast<std::size_t>(sliceMove(s, m));
        });
    gPrune.cpSliceEp = bfs(static_cast<std::size_t>(kCpCount) * kSliceEpCount, kNumPhase2Moves, "cp x sliceEp",
        [](std::size_t i, int j) {
            int c = static_cast<int>(i / kSliceEpCount), s = static_cast<int>(i % kSliceEpCount);
            return static_cast<std::size_t>(cpMove(c, j)) * kSliceEpCount + static_cast<std::size_t>(sliceEpMove(s, j));
        });
    gPrune.udEpSliceEp = bfs(static_cast<std::size_t>(kUdEpCount) * kSliceEpCount, kNumPhase2Moves, "udEp x sliceEp",
        [](std::size_t i, int j) {
            int u = static_cast<int>(i / kSliceEpCount), s = static_cast<int>(i % kSliceEpCount);
            return static_cast<std::size_t>(udEpMove(u, j)) * kSliceEpCount + static_cast<std::size_t>(sliceEpMove(s, j));
        });
}

}  // namespace cube
