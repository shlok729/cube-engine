// solve_cli.cpp - Native reference driver for WASM parity checks.
// stdin: one scramble per line (Singmaster moves). stdout per line: <facelets>\t<solve json>
// usage: solve_cli [budget_ms=0]
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "cubie.hpp"
#include "defs.hpp"
#include "search.hpp"

int main(int argc, char** argv) {
    const int budgetMs = argc > 1 ? std::atoi(argv[1]) : 0;
    cube::initEngine();
    std::string line;
    while (std::getline(std::cin, line)) {
        std::vector<cube::Move> seq;
        std::string err;
        if (!cube::parseSequence(line, seq, &err)) {
            std::fprintf(stderr, "bad scramble '%s': %s\n", line.c_str(), err.c_str());
            return 2;
        }
        cube::CubieCube c;
        c.apply(seq);
        const std::string f = c.toFacelets();
        std::printf("%s\t%s\n", f.c_str(), cube::solveFacelets(f, budgetMs).toJson().c_str());
    }
    return 0;
}
