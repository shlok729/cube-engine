// search.hpp - Kociemba Two-Phase IDA* solver.
#pragma once

#include <cstdint>
#include <string>

#include "cubie.hpp"

namespace cube {

struct SolveResult {
    bool ok = false;
    std::string error;
    std::string solution;  // space-separated Singmaster moves ("" for an already-solved cube)
    int moveCount = 0;
    int phase1Moves = 0;
    int phase2Moves = 0;
    double solveMs = 0.0;
    std::uint64_t nodesSearched = 0;

    // {"ok":true,"solution":"...","moveCount":19,"phase1Moves":8,"phase2Moves":11,"solveMs":4.2,"nodesSearched":14820}
    // or {"ok":false,"error":"..."}
    std::string toJson() const;
};

// Builds move + pruning tables (idempotent). Returns the wall-clock ms the FIRST call took
// (later calls return that same value without redoing any work).
double initEngine();

// Validates, then solves. After the first solution is found the search keeps looking for
// shorter ones until `budgetMs` has elapsed or no shorter solution can exist. The first
// solution is always completed, even if it takes longer than the budget.
SolveResult solveFacelets(const std::string& facelets, int budgetMs);
SolveResult solveCube(const CubieCube& cube, int budgetMs);

}  // namespace cube
