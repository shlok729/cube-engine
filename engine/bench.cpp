// bench.cpp - Native test + benchmark driver for the CubeEngine solver.
//   g++ -O3 -std=c++20 -Wall -Wextra engine/*.cpp -o engine/bench.exe
//   engine/bench.exe [budget_ms=50] [scrambles=1000]
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

#include "coords.hpp"
#include "cubie.hpp"
#include "defs.hpp"
#include "pruning.hpp"
#include "search.hpp"
#include "validator.hpp"

using namespace cube;

namespace {

int g_pass = 0, g_fail = 0;

void check(bool cond, const std::string& name) {
    if (cond) {
        ++g_pass;
    } else {
        ++g_fail;
        std::printf("  FAIL: %s\n", name.c_str());
    }
}

CubieCube applySeq(const std::string& alg, CubieCube c = CubieCube()) {
    std::vector<Move> seq;
    std::string err;
    if (!parseSequence(alg, seq, &err)) {
        std::printf("  bad test algorithm '%s': %s\n", alg.c_str(), err.c_str());
        std::exit(2);
    }
    c.apply(seq);
    return c;
}

// ---- independent geometric oracle: moves stickers in 3D, no cubie tables involved ----
struct V3 { int x, y, z; };
struct Sticker { V3 pos, n; };

Sticker stickerOf(int face, int idx) {
    int row = idx / 3, col = idx % 3;
    switch (face) {
        case 0: return {{col - 1, 1, row - 1}, {0, 1, 0}};     // U
        case 1: return {{1, 1 - row, 1 - col}, {1, 0, 0}};     // R
        case 2: return {{col - 1, 1 - row, 1}, {0, 0, 1}};     // F
        case 3: return {{col - 1, -1, 1 - row}, {0, -1, 0}};   // D
        case 4: return {{-1, 1 - row, col - 1}, {-1, 0, 0}};   // L
        default: return {{1 - col, 1 - row, -1}, {0, 0, -1}};  // B
    }
}

V3 rotCW(V3 n, V3 v) {  // clockwise quarter turn about outward axis n: v' = -(n x v) + n (n.v)
    V3 cr = {n.y * v.z - n.z * v.y, n.z * v.x - n.x * v.z, n.x * v.y - n.y * v.x};
    int dot = n.x * v.x + n.y * v.y + n.z * v.z;
    return {-cr.x + n.x * dot, -cr.y + n.y * dot, -cr.z + n.z * dot};
}

int stickerIndex(V3 pos, V3 n) {
    for (int i = 0; i < 54; ++i) {
        Sticker s = stickerOf(i / 9, i % 9);
        if (s.pos.x == pos.x && s.pos.y == pos.y && s.pos.z == pos.z && s.n.x == n.x && s.n.y == n.y && s.n.z == n.z)
            return i;
    }
    return -1;
}

std::string oracleMove(const std::string& f, Move m) {
    const int face = static_cast<int>(faceOf(m));
    const V3 n = stickerOf(face, 4).n;
    std::string cur = f;
    for (int p = 0; p < powerOf(m); ++p) {
        std::string next = cur;
        for (int i = 0; i < 54; ++i) {
            Sticker s = stickerOf(i / 9, i % 9);
            if (s.pos.x * n.x + s.pos.y * n.y + s.pos.z * n.z != 1) continue;
            int j = stickerIndex(rotCW(n, s.pos), rotCW(n, s.n));
            next[static_cast<std::size_t>(j)] = cur[static_cast<std::size_t>(i)];
        }
        cur = next;
    }
    return cur;
}

std::string swapped(std::string s, std::initializer_list<std::pair<int, int>> pairs) {
    for (auto [a, b] : pairs) std::swap(s[static_cast<std::size_t>(a)], s[static_cast<std::size_t>(b)]);
    return s;
}

double percentile(std::vector<double> v, double p) {  // nearest-rank
    std::sort(v.begin(), v.end());
    std::size_t k = static_cast<std::size_t>(std::max(1.0, std::ceil(p / 100.0 * static_cast<double>(v.size()))));
    return v[std::min(k, v.size()) - 1];
}

}  // namespace

int main(int argc, char** argv) {
    const int budgetMs = argc > 1 ? std::atoi(argv[1]) : 50;
    const int scrambles = argc > 2 ? std::atoi(argv[2]) : 1000;
    const std::string solved(kSolvedFacelets);

    std::printf("== init ==\n");
    const double initMs = initEngine();
    std::printf("init time: %.1f ms\n", initMs);
    const std::size_t pruneBytes = gPrune.bytes();
    std::printf("pruning tables: twistxslice %zu B, flipxslice %zu B, cpxsliceEp %zu B, udEpxsliceEp %zu B\n",
                gPrune.twistSlice.size(), gPrune.flipSlice.size(), gPrune.cpSliceEp.size(), gPrune.udEpSliceEp.size());
    std::printf("pruning table RAM: %zu bytes = %.3f MB (move tables: %zu bytes)\n", pruneBytes,
                static_cast<double>(pruneBytes) / (1024.0 * 1024.0), gMoves.bytes());

    std::mt19937 rng(12345);
    auto randomState = [&](int len) {
        CubieCube c;
        int last = -1;
        for (int i = 0; i < len; ++i) {
            int face;
            do { face = static_cast<int>(rng() % 6); } while (!canFollow(last, face));
            last = face;
            c.apply(makeMove(static_cast<Face>(face), static_cast<int>(rng() % 3) + 1));
        }
        return c;
    };

    std::printf("== coordinates ==\n");
    {
        CubieCube s;
        check(twistCoord(s) == 0 && flipCoord(s) == 0 && sliceCoord(s) == 0 && cpCoord(s) == 0 &&
                  udEpCoord(s) == 0 && sliceEpCoord(s) == 0, "solved cube has all-zero coordinates");
        bool ok = true;
        for (int v = 0; v < kTwistCount; ++v) { CubieCube c; setTwist(c, v); ok = ok && twistCoord(c) == v; }
        check(ok, "twist set/get round trip");
        ok = true;
        for (int v = 0; v < kFlipCount; ++v) { CubieCube c; setFlip(c, v); ok = ok && flipCoord(c) == v; }
        check(ok, "flip set/get round trip");
        ok = true;
        for (int v = 0; v < kSliceCount; ++v) { CubieCube c; setSlice(c, v); ok = ok && sliceCoord(c) == v; }
        check(ok, "slice set/get round trip");
        ok = true;
        for (int v = 0; v < kCpCount; ++v) { CubieCube c; setCp(c, v); ok = ok && cpCoord(c) == v; }
        check(ok, "cp set/get round trip");
        ok = true;
        for (int v = 0; v < kUdEpCount; ++v) { CubieCube c; setUdEp(c, v); ok = ok && udEpCoord(c) == v; }
        check(ok, "udEp set/get round trip");
        ok = true;
        for (int v = 0; v < kSliceEpCount; ++v) { CubieCube c; setSliceEp(c, v); ok = ok && sliceEpCoord(c) == v; }
        check(ok, "sliceEp set/get round trip");
        // Move tables must agree with real cubie moves on random states.
        ok = true;
        for (int i = 0; i < 200; ++i) {
            CubieCube c = randomState(30);
            for (int m = 0; m < kNumMoves; ++m) {
                CubieCube d = c;
                d.apply(static_cast<Move>(m));
                ok = ok && twistMove(twistCoord(c), m) == twistCoord(d) && flipMove(flipCoord(c), m) == flipCoord(d) &&
                     sliceMove(sliceCoord(c), m) == sliceCoord(d);
            }
        }
        check(ok, "phase 1 move tables match cubie moves");
    }

    std::printf("== single moves ==\n");
    {
        check(CubieCube().toFacelets() == solved, "solved cube -> facelets");
        CubieCube parsed;
        check(CubieCube::fromFacelets(solved, parsed) && parsed.isSolved(), "solved facelets -> cube");
        bool allMatch = true, inverses = true, fourth = true;
        for (int m = 0; m < kNumMoves; ++m) {
            const Move mv = static_cast<Move>(m);
            CubieCube c;
            c.apply(mv);
            if (c.toFacelets() != oracleMove(solved, mv)) {
                allMatch = false;
                std::printf("  mismatch vs oracle for move %s\n", moveToString(mv).c_str());
            }
            CubieCube r = c;
            r.apply(inverse(mv));
            inverses = inverses && r.isSolved();
            CubieCube q;
            if (powerOf(mv) != 3) {
                for (int k = 0; k < 4 / powerOf(mv); ++k) q.apply(mv);
                fourth = fourth && q.isSolved();
            }
        }
        check(allMatch, "all 18 moves from solved match the 3D oracle");
        check(inverses, "m followed by inverse(m) is identity (18 moves)");
        check(fourth, "X^4 and X2^2 are identity");
        bool u4 = true;
        for (int f = 0; f < 6; ++f) {
            CubieCube q;
            for (int k = 0; k < 4; ++k) q.apply(makeMove(static_cast<Face>(f), 1));
            u4 = u4 && q.isSolved();
        }
        check(u4, "quarter turn applied 4 times is identity (6 faces)");
        // random states + round trip through facelets
        bool ok = true;
        for (int i = 0; i < 300; ++i) {
            CubieCube c = randomState(25);
            std::string f = c.toFacelets();
            CubieCube back;
            ok = ok && CubieCube::fromFacelets(f, back) && back == c;
            ok = ok && validateFacelets(f).ok;
            for (int m = 0; m < kNumMoves; ++m) {
                CubieCube d = c;
                d.apply(static_cast<Move>(m));
                ok = ok && d.toFacelets() == oracleMove(f, static_cast<Move>(m));
            }
        }
        check(ok, "random states: facelet round trip, validity, and oracle agreement for all 18 moves");
        // Singmaster parsing
        std::vector<Move> seq;
        std::string err;
        check(parseSequence("R U R' U' F2 B", seq, &err) && formatSequence(seq) == "R U R' U' F2 B", "parse/format round trip");
        check(!parseSequence("R U X", seq, &err) && !err.empty(), "parse rejects invalid token");
    }

    std::printf("== known algorithms ==\n");
    {
        check(applySeq("R U R' U' R U R' U' R U R' U' R U R' U' R U R' U' R U R' U'").isSolved(), "sexy move x6 = identity");
        check(!applySeq("R U R' U' R U R' U' R U R' U'").isSolved(), "sexy move x3 is not identity");
        const std::string tperm = "R U R' U' R' F R2 U' R' U' R U R' F'";
        check(!applySeq(tperm).isSolved(), "T-perm is not identity");
        check(applySeq(tperm + " " + tperm).isSolved(), "T-perm twice = identity");
        CubieCube sf = applySeq("U R2 F B R B2 R U2 L B2 R U' D' R2 F R' L B2 U2 F2");
        check(sf.toFacelets() == "UBULURUFURURFRBRDRFUFLFRFDFDFDLDRDBDLULBLFLDLBUBRBLBDB", "superflip facelets match reference");
        SolveResult t = solveFacelets(tperm.empty() ? solved : applySeq(tperm).toFacelets(), 200);
        CubieCube tc = applySeq(tperm);
        std::vector<Move> sol;
        parseSequence(t.solution, sol);
        tc.apply(sol);
        check(t.ok && tc.isSolved(), "T-perm solved (" + std::to_string(t.moveCount) + " moves)");
        SolveResult z = solveFacelets(solved, 10);
        check(z.ok && z.moveCount == 0 && z.solution.empty(), "already-solved cube -> 0 moves");
        SolveResult s = solveFacelets(sf.toFacelets(), 1000);
        CubieCube sc = sf;
        parseSequence(s.solution, sol);
        sc.apply(sol);
        check(s.ok && sc.isSolved(), "superflip solved (" + std::to_string(s.moveCount) + " moves, " +
                                         std::to_string(s.solveMs) + " ms)");
        std::printf("  superflip: %s\n", s.solution.c_str());
    }

    std::printf("== validator ==\n");
    {
        auto expect = [&](const std::string& name, const std::string& f, ValidationCode code) {
            ValidationResult r = validateFacelets(f);
            std::printf("  [%s] %s\n", name.c_str(), r.toJson().c_str());
            check(!r.ok && r.code == code && !r.error.empty(), name);
        };
        check(validateFacelets(solved).toJson() == "{\"ok\":true}", "solved is valid");
        expect("(a) length 53", solved.substr(0, 53), ValidationCode::BadLengthOrChar);
        expect("(a) invalid char", swapped(solved, {}).replace(0, 1, "X"), ValidationCode::BadLengthOrChar);
        expect("(b) swapped centers", swapped(solved, {{4, 13}}), ValidationCode::BadCenter);
        { std::string s = solved; s[0] = 'R'; expect("(c) bad color count", s, ValidationCode::BadColorCount); }
        expect("(d) impossible corner (U/D mismatch)", swapped(solved, {{8, 35}}), ValidationCode::BadPiece);
        expect("(d) impossible edge (U+D)", swapped(solved, {{10, 28}}), ValidationCode::BadPiece);
        expect("(d) mirrored corner", swapped(solved, {{9, 20}}), ValidationCode::BadPiece);
        {
            ValidationResult r = validateFacelets(swapped(solved, {{19, 12}}));  // UF now shows UR
            check(!r.ok && r.code == ValidationCode::BadPiece && r.error.find("Duplicate edge") != std::string::npos, "(d) duplicate edge");
            std::printf("  [(d) duplicate edge] %s\n", r.toJson().c_str());
        }
        {   // corner twist: rotate URF stickers (U9,R1,F3)
            std::string s = solved;
            s[8] = 'F'; s[9] = 'U'; s[20] = 'R';
            expect("(e) twisted corner", s, ValidationCode::CornerTwist);
        }
        expect("(f) flipped edge", swapped(solved, {{5, 10}}), ValidationCode::EdgeFlip);
        expect("(g) swapped edges (parity)", swapped(solved, {{5, 7}, {10, 19}}), ValidationCode::ParityMismatch);
    }

    std::printf("== random scrambles (%d, seed 12345, budget %d ms) ==\n", scrambles, budgetMs);
    int pass = 0, failed = 0;
    std::vector<double> times;
    std::vector<int> lens;
    std::uint64_t nodesTotal = 0;
    for (int i = 0; i < scrambles; ++i) {
        CubieCube c;
        int len = 25 + static_cast<int>(rng() % 11);
        int last = -1;
        for (int k = 0; k < len; ++k) {
            int face;
            do { face = static_cast<int>(rng() % 6); } while (!canFollow(last, face));
            last = face;
            c.apply(makeMove(static_cast<Face>(face), static_cast<int>(rng() % 3) + 1));
        }
        SolveResult r = solveFacelets(c.toFacelets(), budgetMs);
        bool good = false;
        if (r.ok) {
            std::vector<Move> sol;
            CubieCube t = c;
            if (parseSequence(r.solution, sol) && static_cast<int>(sol.size()) == r.moveCount &&
                r.phase1Moves + r.phase2Moves == r.moveCount) {
                t.apply(sol);
                good = t.isSolved();
            }
        }
        if (good) {
            ++pass;
            times.push_back(r.solveMs);
            lens.push_back(r.moveCount);
            nodesTotal += r.nodesSearched;
        } else {
            ++failed;
            std::printf("  scramble %d FAILED: %s\n", i, r.ok ? "solution does not solve cube" : r.error.c_str());
        }
    }
    check(failed == 0, "all random scrambles solved");

    std::printf("\n== summary ==\n");
    std::printf("init time            : %.1f ms\n", initMs);
    std::printf("pruning table RAM    : %zu bytes (%.3f MB)\n", pruneBytes, static_cast<double>(pruneBytes) / (1024.0 * 1024.0));
    std::printf("scrambles pass/fail  : %d / %d\n", pass, failed);
    if (!lens.empty()) {
        double sum = 0;
        for (int l : lens) sum += l;
        std::printf("moves avg/min/max    : %.2f / %d / %d\n", sum / static_cast<double>(lens.size()),
                    *std::min_element(lens.begin(), lens.end()), *std::max_element(lens.begin(), lens.end()));
        std::printf("solve ms p50/p95/p99 : %.2f / %.2f / %.2f\n", percentile(times, 50), percentile(times, 95), percentile(times, 99));
        std::printf("avg nodes explored   : %.0f\n", static_cast<double>(nodesTotal) / static_cast<double>(lens.size()));
    }
    std::printf("checks passed/failed : %d / %d\n", g_pass, g_fail);
    return (g_fail == 0 && failed == 0) ? 0 : 1;
}
