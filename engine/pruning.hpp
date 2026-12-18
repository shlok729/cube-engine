// pruning.hpp - BFS-generated pruning tables, packed as 4-bit nibbles (two entries per byte).
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "coords.hpp"

namespace cube {

struct PruningTables {
    std::vector<std::uint8_t> twistSlice;   // index = twist * 495 + slice      (2187 * 495)
    std::vector<std::uint8_t> flipSlice;    // index = flip  * 495 + slice      (2048 * 495)
    std::vector<std::uint8_t> cpSliceEp;    // index = cp    * 24  + sliceEp    (40320 * 24)
    std::vector<std::uint8_t> udEpSliceEp;  // index = udEp  * 24  + sliceEp    (40320 * 24)

    std::size_t bytes() const;  // exact RAM used by the packed tables
};

extern PruningTables gPrune;

void initPruning();  // idempotent; requires initMoveTables()

inline int pruneGet(const std::vector<std::uint8_t>& t, std::size_t i) {
    return (t[i >> 1] >> ((i & 1) * 4)) & 0xF;
}

}  // namespace cube
