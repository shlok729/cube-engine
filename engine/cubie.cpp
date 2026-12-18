#include "cubie.hpp"

namespace cube {

namespace {

struct MoveTable {
    std::array<CubieCube, kNumMoves> cubes;
    MoveTable();
};

// Quarter-turn (clockwise, looking at the face) definitions, in slot terms:
// cp[i] is the slot whose corner moves INTO slot i; co[i] is the twist added on arrival.
struct Basic {
    std::array<std::uint8_t, 8> cp, co;
    std::array<std::uint8_t, 12> ep, eo;
};

CubieCube make(const Basic& b) {
    CubieCube c;
    c.cp = b.cp; c.co = b.co; c.ep = b.ep; c.eo = b.eo;
    return c;
}

MoveTable::MoveTable() {
    const Basic basics[kNumFaces] = {
        // U
        {{UBR, URF, UFL, ULB, DFR, DLF, DBL, DRB}, {0, 0, 0, 0, 0, 0, 0, 0},
         {UB, UR, UF, UL, DR, DF, DL, DB, FR, FL, BL, BR}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        // R
        {{DFR, UFL, ULB, URF, DRB, DLF, DBL, UBR}, {2, 0, 0, 1, 1, 0, 0, 2},
         {FR, UF, UL, UB, BR, DF, DL, DB, DR, FL, BL, UR}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        // F
        {{UFL, DLF, ULB, UBR, URF, DFR, DBL, DRB}, {1, 2, 0, 0, 2, 1, 0, 0},
         {UR, FL, UL, UB, DR, FR, DL, DB, UF, DF, BL, BR}, {0, 1, 0, 0, 0, 1, 0, 0, 1, 1, 0, 0}},
        // D
        {{URF, UFL, ULB, UBR, DLF, DBL, DRB, DFR}, {0, 0, 0, 0, 0, 0, 0, 0},
         {UR, UF, UL, UB, DF, DL, DB, DR, FR, FL, BL, BR}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        // L
        {{URF, ULB, DBL, UBR, DFR, UFL, DLF, DRB}, {0, 1, 2, 0, 0, 2, 1, 0},
         {UR, UF, BL, UB, DR, DF, FL, DB, FR, UL, DL, BR}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        // B
        {{URF, UFL, UBR, DRB, DFR, DLF, ULB, DBL}, {0, 0, 1, 2, 0, 0, 2, 1},
         {UR, UF, UL, BR, DR, DF, DL, BL, FR, FL, UB, DB}, {0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 1}},
    };
    for (int f = 0; f < kNumFaces; ++f) {
        CubieCube q = make(basics[f]);
        cubes[static_cast<std::size_t>(f * 3)] = q;
        cubes[static_cast<std::size_t>(f * 3 + 1)] = q * q;
        cubes[static_cast<std::size_t>(f * 3 + 2)] = q * q * q;
    }
}

}  // namespace

CubieCube::CubieCube() {
    for (std::size_t i = 0; i < 8; ++i) { cp[i] = static_cast<std::uint8_t>(i); co[i] = 0; }
    for (std::size_t i = 0; i < 12; ++i) { ep[i] = static_cast<std::uint8_t>(i); eo[i] = 0; }
}

CubieCube CubieCube::operator*(const CubieCube& b) const {
    CubieCube r;
    for (std::size_t i = 0; i < 8; ++i) {
        r.cp[i] = cp[b.cp[i]];
        r.co[i] = static_cast<std::uint8_t>((co[b.cp[i]] + b.co[i]) % 3);
    }
    for (std::size_t i = 0; i < 12; ++i) {
        r.ep[i] = ep[b.ep[i]];
        r.eo[i] = static_cast<std::uint8_t>((eo[b.ep[i]] + b.eo[i]) % 2);
    }
    return r;
}

bool CubieCube::operator==(const CubieCube& o) const {
    return cp == o.cp && co == o.co && ep == o.ep && eo == o.eo;
}

const CubieCube& CubieCube::moveCube(Move m) {
    static const MoveTable table;
    return table.cubes[static_cast<std::size_t>(m)];
}

void CubieCube::apply(Move m) { *this = *this * moveCube(m); }

void CubieCube::apply(const std::vector<Move>& seq) {
    for (Move m : seq) apply(m);
}

bool CubieCube::isSolved() const { return *this == CubieCube(); }

std::string CubieCube::toFacelets() const {
    std::string f(kSolvedFacelets);  // centers are fixed
    for (std::size_t i = 0; i < 8; ++i) {
        std::size_t j = cp[i];
        std::size_t ori = co[i];
        for (std::size_t n = 0; n < 3; ++n)
            f[static_cast<std::size_t>(kCornerFacelet[i][(n + ori) % 3])] =
                kFaceChars[static_cast<std::size_t>(kCornerColor[j][n])];
    }
    for (std::size_t i = 0; i < 12; ++i) {
        std::size_t j = ep[i];
        std::size_t ori = eo[i];
        for (std::size_t n = 0; n < 2; ++n)
            f[static_cast<std::size_t>(kEdgeFacelet[i][(n + ori) % 2])] =
                kFaceChars[static_cast<std::size_t>(kEdgeColor[j][n])];
    }
    return f;
}

bool CubieCube::fromFacelets(const std::string& s, CubieCube& out, std::string* error) {
    auto fail = [&](const std::string& msg) {
        if (error) *error = msg;
        return false;
    };
    if (s.size() != static_cast<std::size_t>(kFaceletCount)) return fail("Facelet string must be 54 characters");
    int col[kFaceletCount];
    for (std::size_t i = 0; i < s.size(); ++i) {
        col[i] = faceFromChar(s[i]);
        if (col[i] < 0) return fail("Invalid facelet character");
    }
    CubieCube c;
    for (std::size_t i = 0; i < 8; ++i) {
        std::size_t ori = 0;
        for (; ori < 3; ++ori) {
            int k = col[kCornerFacelet[i][ori]];
            if (k == static_cast<int>(Face::U) || k == static_cast<int>(Face::D)) break;
        }
        if (ori == 3) return fail(std::string("Corner slot ") + kCornerNames[i] + " has no U/D sticker");
        int c1 = col[kCornerFacelet[i][(ori + 1) % 3]];
        int c2 = col[kCornerFacelet[i][(ori + 2) % 3]];
        bool found = false;
        for (std::size_t j = 0; j < 8 && !found; ++j) {
            if (c1 == static_cast<int>(kCornerColor[j][1]) && c2 == static_cast<int>(kCornerColor[j][2]) &&
                col[kCornerFacelet[i][ori]] == static_cast<int>(kCornerColor[j][0])) {
                c.cp[i] = static_cast<std::uint8_t>(j);
                c.co[i] = static_cast<std::uint8_t>(ori);
                found = true;
            }
        }
        if (!found) return fail(std::string("Corner slot ") + kCornerNames[i] + " holds an impossible corner");
    }
    for (std::size_t i = 0; i < 12; ++i) {
        int a = col[kEdgeFacelet[i][0]];
        int b = col[kEdgeFacelet[i][1]];
        bool found = false;
        for (std::size_t j = 0; j < 12 && !found; ++j) {
            if (a == static_cast<int>(kEdgeColor[j][0]) && b == static_cast<int>(kEdgeColor[j][1])) {
                c.ep[i] = static_cast<std::uint8_t>(j); c.eo[i] = 0; found = true;
            } else if (a == static_cast<int>(kEdgeColor[j][1]) && b == static_cast<int>(kEdgeColor[j][0])) {
                c.ep[i] = static_cast<std::uint8_t>(j); c.eo[i] = 1; found = true;
            }
        }
        if (!found) return fail(std::string("Edge slot ") + kEdgeNames[i] + " holds an impossible edge");
    }
    out = c;
    return true;
}

}  // namespace cube
