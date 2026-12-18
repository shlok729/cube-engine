// coords.hpp - Phase 1 / Phase 2 coordinates and programmatically generated move tables.
#pragma once

#include <cstdint>
#include <vector>

#include "cubie.hpp"

namespace cube {

inline constexpr int kTwistCount = 2187;    // 3^7
inline constexpr int kFlipCount = 2048;     // 2^11
inline constexpr int kSliceCount = 495;     // C(12,4)
inline constexpr int kCpCount = 40320;      // 8!
inline constexpr int kUdEpCount = 40320;    // 8!  (valid inside G1)
inline constexpr int kSliceEpCount = 24;    // 4!  (valid inside G1)

// --- coordinate extraction (solved cube = 0 for every coordinate)
int twistCoord(const CubieCube& c);
int flipCoord(const CubieCube& c);
int sliceCoord(const CubieCube& c);     // which 4 slots hold the UD-slice edges (FR, FL, BL, BR)
int cpCoord(const CubieCube& c);
int udEpCoord(const CubieCube& c);      // permutation of ep[0..7]; only meaningful when sliceCoord == 0
int sliceEpCoord(const CubieCube& c);   // permutation of ep[8..11]; only meaningful when sliceCoord == 0

// --- coordinate -> cubie (other components left at identity)
void setTwist(CubieCube& c, int v);
void setFlip(CubieCube& c, int v);
void setSlice(CubieCube& c, int v);
void setCp(CubieCube& c, int v);
void setUdEp(CubieCube& c, int v);
void setSliceEp(CubieCube& c, int v);

// Flat tables: table[coord * moves + move]. Phase 2 tables use the index into kPhase2Moves.
struct MoveTables {
    std::vector<std::uint16_t> twist;    // [2187][18]
    std::vector<std::uint16_t> flip;     // [2048][18]
    std::vector<std::uint16_t> slice;    // [495][18]
    std::vector<std::uint16_t> cp;       // [40320][10]
    std::vector<std::uint16_t> udEp;     // [40320][10]
    std::vector<std::uint16_t> sliceEp;  // [24][10]

    std::size_t bytes() const;
};

extern MoveTables gMoves;

void initMoveTables();  // idempotent

inline int twistMove(int c, int m) { return gMoves.twist[static_cast<std::size_t>(c * kNumMoves + m)]; }
inline int flipMove(int c, int m) { return gMoves.flip[static_cast<std::size_t>(c * kNumMoves + m)]; }
inline int sliceMove(int c, int m) { return gMoves.slice[static_cast<std::size_t>(c * kNumMoves + m)]; }
inline int cpMove(int c, int j) { return gMoves.cp[static_cast<std::size_t>(c * kNumPhase2Moves + j)]; }
inline int udEpMove(int c, int j) { return gMoves.udEp[static_cast<std::size_t>(c * kNumPhase2Moves + j)]; }
inline int sliceEpMove(int c, int j) { return gMoves.sliceEp[static_cast<std::size_t>(c * kNumPhase2Moves + j)]; }

}  // namespace cube
