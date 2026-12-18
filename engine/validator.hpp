// validator.hpp - Facelet validation with explicit, human-readable errors.
#pragma once

#include <string>

#include "cubie.hpp"

namespace cube {

// Stages, in the exact order they are checked.
enum class ValidationCode {
    Ok,
    BadLengthOrChar,   // (a)
    BadCenter,         // (b)
    BadColorCount,     // (c)
    BadPiece,          // (d) missing / duplicate / impossible corner or edge
    CornerTwist,       // (e)
    EdgeFlip,          // (f)
    ParityMismatch,    // (g)
};

struct ValidationResult {
    bool ok = true;
    ValidationCode code = ValidationCode::Ok;
    std::string error;
    std::string toJson() const;  // {"ok":true} or {"ok":false,"error":"..."}
};

// Validates a 54-char URFDLB facelet string. If `out` is given and the string is valid,
// it receives the parsed cube.
ValidationResult validateFacelets(const std::string& facelets, CubieCube* out = nullptr);

std::string jsonEscape(const std::string& s);

}  // namespace cube
