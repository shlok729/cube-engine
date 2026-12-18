#include "coords.hpp"

#include <stdexcept>

namespace cube {

MoveTables gMoves;

namespace {

struct Binomials {
    int c[13][13];
    Binomials() {
        for (int n = 0; n < 13; ++n) {
            c[n][0] = 1;
            for (int k = 1; k < 13; ++k) c[n][k] = (n == 0) ? 0 : c[n - 1][k - 1] + c[n - 1][k];
        }
    }
};
const Binomials kC;

// Lehmer-code rank of a permutation of 0..n-1 (identity -> 0).
int permRank(const std::uint8_t* p, int n) {
    int r = 0;
    for (int i = 0; i < n - 1; ++i) {
        int smaller = 0;
        for (int j = i + 1; j < n; ++j)
            if (p[j] < p[i]) ++smaller;
        r = r * (n - i) + smaller;
    }
    return r;
}

void permUnrank(int r, std::uint8_t* p, int n) {
    int digit[8] = {0};
    for (int i = n - 2; i >= 0; --i) {
        digit[i] = r % (n - i);
        r /= (n - i);
    }
    bool used[8] = {false};
    for (int i = 0; i < n; ++i) {
        int skip = digit[i];
        for (int v = 0; v < n; ++v) {
            if (used[v]) continue;
            if (skip == 0) { p[i] = static_cast<std::uint8_t>(v); used[v] = true; break; }
            --skip;
        }
    }
}

}  // namespace

// ------------------------------------------------------------------ coordinates
int twistCoord(const CubieCube& c) {
    int v = 0;
    for (std::size_t i = 0; i < 7; ++i) v = v * 3 + c.co[i];
    return v;
}

int flipCoord(const CubieCube& c) {
    int v = 0;
    for (std::size_t i = 0; i < 11; ++i) v = v * 2 + c.eo[i];
    return v;
}

// Combinatorial number system over mirrored slot positions q = 11 - slot, so the solved
// layout (slice edges in slots 8..11 -> q = 0..3) ranks 0.
int sliceCoord(const CubieCube& c) {
    int rank = 0, k = 0;
    for (int slot = 11; slot >= 0; --slot) {
        if (c.ep[static_cast<std::size_t>(slot)] >= FR) {
            ++k;
            rank += kC.c[11 - slot][k];
        }
    }
    return rank;
}

int cpCoord(const CubieCube& c) { return permRank(c.cp.data(), 8); }
int udEpCoord(const CubieCube& c) { return permRank(c.ep.data(), 8); }

int sliceEpCoord(const CubieCube& c) {
    std::uint8_t p[4];
    for (std::size_t i = 0; i < 4; ++i) p[i] = static_cast<std::uint8_t>(c.ep[8 + i] - 8);
    return permRank(p, 4);
}

void setTwist(CubieCube& c, int v) {
    int sum = 0;
    for (int i = 6; i >= 0; --i) {
        c.co[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(v % 3);
        sum += v % 3;
        v /= 3;
    }
    c.co[7] = static_cast<std::uint8_t>((3 - sum % 3) % 3);
}

void setFlip(CubieCube& c, int v) {
    int sum = 0;
    for (int i = 10; i >= 0; --i) {
        c.eo[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(v % 2);
        sum += v % 2;
        v /= 2;
    }
    c.eo[11] = static_cast<std::uint8_t>(sum % 2);
}

void setSlice(CubieCube& c, int v) {
    bool isSlice[12] = {false};
    for (int k = 4; k >= 1; --k) {
        int q = 11;
        while (kC.c[q][k] > v) --q;
        v -= kC.c[q][k];
        isSlice[11 - q] = true;
    }
    std::uint8_t nextSlice = FR, nextOther = UR;
    for (std::size_t slot = 0; slot < 12; ++slot)
        c.ep[slot] = isSlice[slot] ? nextSlice++ : nextOther++;
}

void setCp(CubieCube& c, int v) { permUnrank(v, c.cp.data(), 8); }
void setUdEp(CubieCube& c, int v) { permUnrank(v, c.ep.data(), 8); }

void setSliceEp(CubieCube& c, int v) {
    std::uint8_t p[4];
    permUnrank(v, p, 4);
    for (std::size_t i = 0; i < 4; ++i) c.ep[8 + i] = static_cast<std::uint8_t>(8 + p[i]);
}

// ------------------------------------------------------------------ move tables
std::size_t MoveTables::bytes() const {
    return (twist.size() + flip.size() + slice.size() + cp.size() + udEp.size() + sliceEp.size()) *
           sizeof(std::uint16_t);
}

namespace {

template <class Set, class Get>
void build(std::vector<std::uint16_t>& table, int count, int nMoves, bool phase2, Set set, Get get) {
    table.assign(static_cast<std::size_t>(count) * static_cast<std::size_t>(nMoves), 0);
    for (int v = 0; v < count; ++v) {
        CubieCube base;
        set(base, v);
        for (int j = 0; j < nMoves; ++j) {
            Move m = phase2 ? kPhase2Moves[static_cast<std::size_t>(j)] : static_cast<Move>(j);
            CubieCube moved = base * CubieCube::moveCube(m);
            int r = get(moved);
            if (r < 0 || r >= count) throw std::logic_error("move table generation produced an out-of-range coordinate");
            table[static_cast<std::size_t>(v * nMoves + j)] = static_cast<std::uint16_t>(r);
        }
    }
}

}  // namespace

void initMoveTables() {
    if (!gMoves.twist.empty()) return;
    build(gMoves.twist, kTwistCount, kNumMoves, false, setTwist, twistCoord);
    build(gMoves.flip, kFlipCount, kNumMoves, false, setFlip, flipCoord);
    build(gMoves.slice, kSliceCount, kNumMoves, false, setSlice, sliceCoord);
    build(gMoves.cp, kCpCount, kNumPhase2Moves, true, setCp, cpCoord);
    build(gMoves.udEp, kUdEpCount, kNumPhase2Moves, true, setUdEp, udEpCoord);
    build(gMoves.sliceEp, kSliceEpCount, kNumPhase2Moves, true, setSliceEp, sliceEpCoord);
}

}  // namespace cube
