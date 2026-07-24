#include "protocol/TokenUtils.h"

#include <sstream>
#include <unordered_map>

namespace {

const std::unordered_map<PieceType, char> kPieceTypeLetters{
    { PieceType::K, 'K' }, { PieceType::Q, 'Q' }, { PieceType::R, 'R' },
    { PieceType::B, 'B' }, { PieceType::N, 'N' }, { PieceType::P, 'P' },
};

const std::unordered_map<char, PieceType> kPieceTypesByLetter{
    { 'K', PieceType::K }, { 'Q', PieceType::Q }, { 'R', PieceType::R },
    { 'B', PieceType::B }, { 'N', PieceType::N }, { 'P', PieceType::P },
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
    token += char_from_color(cell->color);
    token += char_from_piece_type(cell->type);

    return token;
}

char TokenUtils::char_from_color(Color color) {
    return (color == Color::w) ? 'w' : 'b';
}

std::optional<Color> TokenUtils::color_from_char(char c) {
    switch (c) {
        case 'w': return Color::w;
        case 'b': return Color::b;
        default: return std::nullopt;
    }
}

char TokenUtils::char_from_piece_type(PieceType type) {
    return kPieceTypeLetters.at(type);
}

std::optional<PieceType> TokenUtils::piece_type_from_char(char c) {
    auto it = kPieceTypesByLetter.find(c);
    if (it == kPieceTypesByLetter.end()) {
        return std::nullopt;
    }
    return it->second;
}
