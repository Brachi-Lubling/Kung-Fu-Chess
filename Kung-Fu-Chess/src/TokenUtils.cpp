#include "TokenUtils.h"

#include <sstream>
#include <unordered_map>

namespace {

const std::unordered_map<PieceType, char> kPieceTypeLetters{
    { PieceType::K, 'K' }, { PieceType::Q, 'Q' }, { PieceType::R, 'R' },
    { PieceType::B, 'B' }, { PieceType::N, 'N' }, { PieceType::P, 'P' },
};

} // namespace

std::vector<std::string> TokenUtils::tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string token;
    while (iss >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

std::string TokenUtils::token_from_cell(const std::optional<Cell>& cell) {
    if (!cell.has_value()) {
        return ".";
    }

    std::string token;
    token += (cell->color == Color::w) ? 'w' : 'b';
    token += kPieceTypeLetters.at(cell->type);

    return token;
}
