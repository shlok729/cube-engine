#include "defs.hpp"

namespace cube {

std::string moveToString(Move m) {
    std::string s(1, kFaceChars[static_cast<std::size_t>(faceOf(m))]);
    int p = powerOf(m);
    if (p == 2) s += '2';
    else if (p == 3) s += '\'';
    return s;
}

bool parseMove(std::string_view token, Move& out) {
    if (token.empty() || token.size() > 2) return false;
    int f = faceFromChar(token[0]);
    if (f < 0) return false;
    int power = 1;
    if (token.size() == 2) {
        if (token[1] == '2') power = 2;
        else if (token[1] == '\'') power = 3;
        else return false;
    }
    out = makeMove(static_cast<Face>(f), power);
    return true;
}

bool parseSequence(std::string_view text, std::vector<Move>& out, std::string* error) {
    out.clear();
    std::size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && (text[i] == ' ' || text[i] == '\t' || text[i] == '\n' || text[i] == '\r')) ++i;
        std::size_t j = i;
        while (j < text.size() && !(text[j] == ' ' || text[j] == '\t' || text[j] == '\n' || text[j] == '\r')) ++j;
        if (j > i) {
            Move m{};
            if (!parseMove(text.substr(i, j - i), m)) {
                if (error) *error = "Invalid move token '" + std::string(text.substr(i, j - i)) + "'";
                out.clear();
                return false;
            }
            out.push_back(m);
        }
        i = j;
    }
    return true;
}

std::string formatSequence(const std::vector<Move>& seq) {
    std::string s;
    for (std::size_t i = 0; i < seq.size(); ++i) {
        if (i) s += ' ';
        s += moveToString(seq[i]);
    }
    return s;
}

}  // namespace cube
