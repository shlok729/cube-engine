#include "validator.hpp"

#include <array>
#include <cstdio>

namespace cube {

std::string jsonEscape(const std::string& s) {
    std::string r;
    for (char ch : s) {
        unsigned char c = static_cast<unsigned char>(ch);
        switch (ch) {
            case '"': r += "\\\""; break;
            case '\\': r += "\\\\"; break;
            case '\n': r += "\\n"; break;
            case '\r': r += "\\r"; break;
            case '\t': r += "\\t"; break;
            default:
                if (c < 0x20 || c >= 0x7F) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    r += buf;
                } else {
                    r += ch;
                }
        }
    }
    return r;
}

std::string ValidationResult::toJson() const {
    if (ok) return "{\"ok\":true}";
    return "{\"ok\":false,\"error\":\"" + jsonEscape(error) + "\"}";
}

namespace {

ValidationResult fail(ValidationCode code, std::string msg) {
    ValidationResult r;
    r.ok = false;
    r.code = code;
    r.error = std::move(msg);
    return r;
}

bool isOddPermutation(const std::uint8_t* p, int n) {
    int inversions = 0;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (p[i] > p[j]) ++inversions;
    return (inversions & 1) != 0;
}

std::string faceName(Face f) { return std::string(1, kFaceChars[static_cast<std::size_t>(f)]); }

}  // namespace

ValidationResult validateFacelets(const std::string& s, CubieCube* out) {
    // (a) length and characters
    if (s.size() != static_cast<std::size_t>(kFaceletCount))
        return fail(ValidationCode::BadLengthOrChar,
                    "Cube string must be exactly 54 characters long, but it has " + std::to_string(s.size()) + ".");
    int col[kFaceletCount];
    for (std::size_t i = 0; i < s.size(); ++i) {
        col[i] = faceFromChar(s[i]);
        if (col[i] < 0) {
            std::string shown = (s[i] >= 0x20 && s[i] < 0x7F) ? std::string(1, s[i]) : "non-printable";
            return fail(ValidationCode::BadLengthOrChar,
                        "Invalid character '" + shown + "' at position " + std::to_string(i) +
                            "; only U, R, F, D, L, B are allowed.");
        }
    }

    // (b) fixed centers
    for (int f = 0; f < kNumFaces; ++f) {
        std::size_t idx = static_cast<std::size_t>(kCenterIndex[static_cast<std::size_t>(f)]);
        if (col[idx] != f)
            return fail(ValidationCode::BadCenter,
                        "Center sticker at position " + std::to_string(idx) + " must be '" +
                            faceName(static_cast<Face>(f)) + "' but is '" + s[idx] + "'.");
    }

    // (c) each color exactly 9 times
    std::array<int, 6> count{};
    for (int c : col) ++count[static_cast<std::size_t>(c)];
    for (int f = 0; f < kNumFaces; ++f) {
        int n = count[static_cast<std::size_t>(f)];
        if (n != 9)
            return fail(ValidationCode::BadColorCount,
                        "Color " + faceName(static_cast<Face>(f)) + " appears " + std::to_string(n) +
                            " times; each color must appear exactly 9 times.");
    }

    // (d) corner / edge pieces: impossible, duplicate, missing
    CubieCube c;
    std::array<int, 8> cornerSeenAt;
    cornerSeenAt.fill(-1);
    for (std::size_t i = 0; i < 8; ++i) {
        std::size_t ori = 0;
        for (; ori < 3; ++ori) {
            int k = col[kCornerFacelet[i][ori]];
            if (k == static_cast<int>(Face::U) || k == static_cast<int>(Face::D)) break;
        }
        std::string stickers;
        for (std::size_t n = 0; n < 3; ++n) stickers += s[static_cast<std::size_t>(kCornerFacelet[i][n])];
        if (ori == 3)
            return fail(ValidationCode::BadPiece, "Impossible corner at slot " + std::string(kCornerNames[i]) +
                                                      ": stickers " + stickers + " include no U or D sticker.");
        int c1 = col[kCornerFacelet[i][(ori + 1) % 3]];
        int c2 = col[kCornerFacelet[i][(ori + 2) % 3]];
        int found = -1;
        for (std::size_t j = 0; j < 8; ++j)
            if (c1 == static_cast<int>(kCornerColor[j][1]) && c2 == static_cast<int>(kCornerColor[j][2])) {
                found = static_cast<int>(j);
                break;
            }
        // The U/D sticker must also match the piece's own U/D color.
        if (found >= 0 && col[kCornerFacelet[i][ori]] != static_cast<int>(kCornerColor[static_cast<std::size_t>(found)][0]))
            found = -1;
        if (found < 0)
            return fail(ValidationCode::BadPiece, "Impossible corner at slot " + std::string(kCornerNames[i]) +
                                                      ": stickers " + stickers + " do not form a real corner piece.");
        if (cornerSeenAt[static_cast<std::size_t>(found)] >= 0)
            return fail(ValidationCode::BadPiece,
                        "Duplicate corner piece " + std::string(kCornerNames[found]) + " found at slots " +
                            kCornerNames[cornerSeenAt[static_cast<std::size_t>(found)]] + " and " + kCornerNames[i] + ".");
        cornerSeenAt[static_cast<std::size_t>(found)] = static_cast<int>(i);
        c.cp[i] = static_cast<std::uint8_t>(found);
        c.co[i] = static_cast<std::uint8_t>(ori);
    }
    for (std::size_t j = 0; j < 8; ++j)
        if (cornerSeenAt[j] < 0)
            return fail(ValidationCode::BadPiece, "Missing corner piece " + std::string(kCornerNames[j]) + ".");

    std::array<int, 12> edgeSeenAt;
    edgeSeenAt.fill(-1);
    for (std::size_t i = 0; i < 12; ++i) {
        int a = col[kEdgeFacelet[i][0]];
        int b = col[kEdgeFacelet[i][1]];
        int found = -1, flip = 0;
        for (std::size_t j = 0; j < 12 && found < 0; ++j) {
            if (a == static_cast<int>(kEdgeColor[j][0]) && b == static_cast<int>(kEdgeColor[j][1])) {
                found = static_cast<int>(j); flip = 0;
            } else if (a == static_cast<int>(kEdgeColor[j][1]) && b == static_cast<int>(kEdgeColor[j][0])) {
                found = static_cast<int>(j); flip = 1;
            }
        }
        if (found < 0) {
            std::string stickers;
            for (std::size_t n = 0; n < 2; ++n) stickers += s[static_cast<std::size_t>(kEdgeFacelet[i][n])];
            return fail(ValidationCode::BadPiece, "Impossible edge at slot " + std::string(kEdgeNames[i]) +
                                                      ": stickers " + stickers + " do not form a real edge piece.");
        }
        if (edgeSeenAt[static_cast<std::size_t>(found)] >= 0)
            return fail(ValidationCode::BadPiece,
                        "Duplicate edge piece " + std::string(kEdgeNames[found]) + " found at slots " +
                            kEdgeNames[edgeSeenAt[static_cast<std::size_t>(found)]] + " and " + kEdgeNames[i] + ".");
        edgeSeenAt[static_cast<std::size_t>(found)] = static_cast<int>(i);
        c.ep[i] = static_cast<std::uint8_t>(found);
        c.eo[i] = static_cast<std::uint8_t>(flip);
    }
    for (std::size_t j = 0; j < 12; ++j)
        if (edgeSeenAt[j] < 0)
            return fail(ValidationCode::BadPiece, "Missing edge piece " + std::string(kEdgeNames[j]) + ".");

    // (e) corner twist
    int twist = 0;
    for (std::size_t i = 0; i < 8; ++i) twist += c.co[i];
    if (twist % 3 != 0)
        return fail(ValidationCode::CornerTwist,
                    "Corner twist error: the corner orientations sum to " + std::to_string(twist) +
                        " (mod 3 = " + std::to_string(twist % 3) +
                        "); a single corner is twisted in place, which cannot happen on a real cube.");

    // (f) edge flip
    int flip = 0;
    for (std::size_t i = 0; i < 12; ++i) flip += c.eo[i];
    if (flip % 2 != 0)
        return fail(ValidationCode::EdgeFlip,
                    "Edge flip error: the number of flipped edges is " + std::to_string(flip) +
                        " (odd); a single edge is flipped in place, which cannot happen on a real cube.");

    // (g) permutation parity
    bool cOdd = isOddPermutation(c.cp.data(), 8);
    bool eOdd = isOddPermutation(c.ep.data(), 12);
    if (cOdd != eOdd)
        return fail(ValidationCode::ParityMismatch,
                    std::string("Parity error: the corner permutation is ") + (cOdd ? "odd" : "even") +
                        " but the edge permutation is " + (eOdd ? "odd" : "even") +
                        "; two pieces are swapped, which cannot happen on a real cube.");

    if (out) *out = c;
    return ValidationResult{};
}

}  // namespace cube
