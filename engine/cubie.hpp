// cubie.hpp - Cubie-level cube representation (8 corners + 12 edges, permutation + orientation).
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "defs.hpp"

namespace cube {

// cp[i] = corner piece sitting in slot i, co[i] = its twist (0..2).
// ep[i] = edge piece sitting in slot i,   eo[i] = its flip  (0..1).
struct CubieCube {
    std::array<std::uint8_t, 8> cp{};
    std::array<std::uint8_t, 8> co{};
    std::array<std::uint8_t, 12> ep{};
    std::array<std::uint8_t, 12> eo{};

    CubieCube();  // solved cube

    // a * b = "apply a, then b". Moves are applied as state = state * moveCube(m).
    CubieCube operator*(const CubieCube& b) const;
    bool operator==(const CubieCube& o) const;

    void apply(Move m);
    void apply(const std::vector<Move>& seq);
    bool isSolved() const;

    std::string toFacelets() const;
    // Parses a facelet string that is already known to be a well-formed, consistent cube.
    // Returns false (with *error) if some corner/edge cannot be identified.
    static bool fromFacelets(const std::string& facelets, CubieCube& out, std::string* error = nullptr);

    // The cube state produced by one move from solved (all 18 are derived from 6 quarter turns).
    static const CubieCube& moveCube(Move m);
};

}  // namespace cube
