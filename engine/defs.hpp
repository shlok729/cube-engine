// defs.hpp - Core definitions: moves, faces, axes, Singmaster parsing/formatting,
// and the canonical 54-char URFDLB facelet mapping (see CLAUDE.md).
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace cube {

// ---------------------------------------------------------------- faces / axes
enum class Face : std::uint8_t { U = 0, R = 1, F = 2, D = 3, L = 4, B = 5 };

inline constexpr int kNumFaces = 6;
inline constexpr int kNumMoves = 18;
inline constexpr int kNumPhase2Moves = 10;

// Axis of a face: 0 = U/D, 1 = R/L, 2 = F/B (works because opposite faces differ by 3).
constexpr int axisOf(Face f) { return static_cast<int>(f) % 3; }
constexpr Face oppositeFace(Face f) { return static_cast<Face>((static_cast<int>(f) + 3) % 6); }

// ---------------------------------------------------------------- moves
// Move value = face * 3 + (power - 1). Suffix 3 means counter-clockwise (X').
enum class Move : std::uint8_t {
    U, U2, U3, R, R2, R3, F, F2, F3, D, D2, D3, L, L2, L3, B, B2, B3
};

constexpr Face faceOf(Move m) { return static_cast<Face>(static_cast<int>(m) / 3); }
constexpr int powerOf(Move m) { return static_cast<int>(m) % 3 + 1; }  // 1, 2 or 3
constexpr Move makeMove(Face f, int power) {
    return static_cast<Move>(static_cast<int>(f) * 3 + (power - 1));
}
constexpr Move inverse(Move m) { return makeMove(faceOf(m), 4 - powerOf(m)); }

// The 10 moves that preserve the subgroup G1 = <U, D, R2, L2, F2, B2>.
inline constexpr std::array<Move, kNumPhase2Moves> kPhase2Moves = {
    Move::U, Move::U2, Move::U3, Move::D, Move::D2, Move::D3,
    Move::R2, Move::L2, Move::F2, Move::B2};

constexpr bool isPhase2Move(Move m) {
    Face f = faceOf(m);
    return f == Face::U || f == Face::D || powerOf(m) == 2;
}

// Canonical ordering: never the same face twice in a row, and for opposite faces
// only U-before-D, R-before-L, F-before-B is allowed. prevFace < 0 means "no previous move".
constexpr bool canFollow(int prevFace, int face) {
    if (prevFace < 0) return true;
    if (prevFace == face) return false;
    return prevFace != face + 3;  // previous was the "later" face of the pair and face the "earlier"
}

// ---------------------------------------------------------------- Singmaster text
std::string moveToString(Move m);
bool parseMove(std::string_view token, Move& out);
// Parses a whitespace-separated sequence. On failure returns false and fills *error (if given).
bool parseSequence(std::string_view text, std::vector<Move>& out, std::string* error = nullptr);
std::string formatSequence(const std::vector<Move>& seq);

// ---------------------------------------------------------------- facelets
inline constexpr int kFaceletCount = 54;
inline constexpr std::string_view kFaceChars = "URFDLB";
inline constexpr std::string_view kSolvedFacelets =
    "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB";
inline constexpr std::array<int, 6> kCenterIndex = {4, 13, 22, 31, 40, 49};

// Facelet index of sticker n (1..9, row-major) on a face.
constexpr int faceletIndex(Face f, int n) { return static_cast<int>(f) * 9 + n - 1; }

// Returns 0..5 for U R F D L B, or -1.
constexpr int faceFromChar(char c) {
    for (int i = 0; i < 6; ++i)
        if (kFaceChars[static_cast<std::size_t>(i)] == c) return i;
    return -1;
}

// ---------------------------------------------------------------- cubie ids
enum Corner : std::uint8_t { URF, UFL, ULB, UBR, DFR, DLF, DBL, DRB };
enum Edge : std::uint8_t { UR, UF, UL, UB, DR, DF, DL, DB, FR, FL, BL, BR };

// Facelet positions of each corner/edge slot. Corner stickers are listed so that the
// first one is the U/D sticker, then clockwise. Matches the layout described in CLAUDE.md.
inline constexpr int kCornerFacelet[8][3] = {
    {faceletIndex(Face::U, 9), faceletIndex(Face::R, 1), faceletIndex(Face::F, 3)},  // URF
    {faceletIndex(Face::U, 7), faceletIndex(Face::F, 1), faceletIndex(Face::L, 3)},  // UFL
    {faceletIndex(Face::U, 1), faceletIndex(Face::L, 1), faceletIndex(Face::B, 3)},  // ULB
    {faceletIndex(Face::U, 3), faceletIndex(Face::B, 1), faceletIndex(Face::R, 3)},  // UBR
    {faceletIndex(Face::D, 3), faceletIndex(Face::F, 9), faceletIndex(Face::R, 7)},  // DFR
    {faceletIndex(Face::D, 1), faceletIndex(Face::L, 9), faceletIndex(Face::F, 7)},  // DLF
    {faceletIndex(Face::D, 7), faceletIndex(Face::B, 9), faceletIndex(Face::L, 7)},  // DBL
    {faceletIndex(Face::D, 9), faceletIndex(Face::R, 9), faceletIndex(Face::B, 7)},  // DRB
};
inline constexpr int kEdgeFacelet[12][2] = {
    {faceletIndex(Face::U, 6), faceletIndex(Face::R, 2)},  // UR
    {faceletIndex(Face::U, 8), faceletIndex(Face::F, 2)},  // UF
    {faceletIndex(Face::U, 4), faceletIndex(Face::L, 2)},  // UL
    {faceletIndex(Face::U, 2), faceletIndex(Face::B, 2)},  // UB
    {faceletIndex(Face::D, 6), faceletIndex(Face::R, 8)},  // DR
    {faceletIndex(Face::D, 2), faceletIndex(Face::F, 8)},  // DF
    {faceletIndex(Face::D, 4), faceletIndex(Face::L, 8)},  // DL
    {faceletIndex(Face::D, 8), faceletIndex(Face::B, 8)},  // DB
    {faceletIndex(Face::F, 6), faceletIndex(Face::R, 4)},  // FR
    {faceletIndex(Face::F, 4), faceletIndex(Face::L, 6)},  // FL
    {faceletIndex(Face::B, 6), faceletIndex(Face::L, 4)},  // BL
    {faceletIndex(Face::B, 4), faceletIndex(Face::R, 6)},  // BR
};

// Colors (as Face values) of the stickers of each solved corner/edge piece, same order as above.
inline constexpr Face kCornerColor[8][3] = {
    {Face::U, Face::R, Face::F}, {Face::U, Face::F, Face::L},
    {Face::U, Face::L, Face::B}, {Face::U, Face::B, Face::R},
    {Face::D, Face::F, Face::R}, {Face::D, Face::L, Face::F},
    {Face::D, Face::B, Face::L}, {Face::D, Face::R, Face::B},
};
inline constexpr Face kEdgeColor[12][2] = {
    {Face::U, Face::R}, {Face::U, Face::F}, {Face::U, Face::L}, {Face::U, Face::B},
    {Face::D, Face::R}, {Face::D, Face::F}, {Face::D, Face::L}, {Face::D, Face::B},
    {Face::F, Face::R}, {Face::F, Face::L}, {Face::B, Face::L}, {Face::B, Face::R},
};

inline constexpr const char* kCornerNames[8] = {"URF", "UFL", "ULB", "UBR", "DFR", "DLF", "DBL", "DRB"};
inline constexpr const char* kEdgeNames[12] = {"UR", "UF", "UL", "UB", "DR", "DF",
                                               "DL", "DB", "FR", "FL", "BL", "BR"};

}  // namespace cube
