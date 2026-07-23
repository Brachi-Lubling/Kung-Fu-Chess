#include "Parser.h"

#include <sstream>
#include <unordered_map>

#include "TokenUtils.h"

namespace {

const std::unordered_map<char, PieceType> kPieceTypesByLetter{
    { 'K', PieceType::K }, { 'Q', PieceType::Q }, { 'R', PieceType::R },
    { 'B', PieceType::B }, { 'N', PieceType::N }, { 'P', PieceType::P },
};

} // namespace

// Parses a two-character token, such as "wK", into a Cell.
Cell Parser::parse_token(const std::string& token) {
    if (token.size() != 2) {
        throw ParseError("UNKNOWN_TOKEN");
    }

    Color color;
    switch (token[0]) {
        case 'w': color = Color::w; break;
        case 'b': color = Color::b; break;
        default: throw ParseError("UNKNOWN_TOKEN");
    }

    auto it = kPieceTypesByLetter.find(token[1]);
    if (it == kPieceTypesByLetter.end()) {
        throw ParseError("UNKNOWN_TOKEN");
    }

    return Cell{ color, it->second };
}

// Parses board text into a Board: blank lines are skipped, and every
// non-blank row must tokenize to the same width as the first one.
Board Parser::parse_board(const std::vector<std::string>& lines) {
    std::vector<std::vector<std::string>> rows;
    size_t width = 0;

    for (const auto& line : lines) {
        std::vector<std::string> tokens = TokenUtils::tokenize(line);
        if (tokens.empty()) {
            continue;
        }

        if (rows.empty()) {
            width = tokens.size();
        } else if (tokens.size() != width) {
            throw ParseError("ROW_WIDTH_MISMATCH");
        }

        rows.push_back(std::move(tokens));
    }

    Board board(static_cast<int>(width), static_cast<int>(rows.size()));

    for (size_t y = 0; y < rows.size(); ++y) {
        for (size_t x = 0; x < rows[y].size(); ++x) {
            const std::string& token = rows[y][x];
            if (token == ".") {
                continue;
            }
            board.place_at(static_cast<int>(x), static_cast<int>(y), parse_token(token));
        }
    }

    return board;
}

Board Parser::standard_starting_board() {
    return parse_board({
        "bR bN bB bQ bK bB bN bR",
        "bP bP bP bP bP bP bP bP",
        ". . . . . . . .",
        ". . . . . . . .",
        ". . . . . . . .",
        ". . . . . . . .",
        "wP wP wP wP wP wP wP wP",
        "wR wN wB wQ wK wB wN wR",
    });
}

std::string Parser::board_to_string(const Board& board) {
    std::ostringstream oss;
    for (int y = 0; y < board.get_height(); ++y) {
        if (y > 0) {
            oss << '\n';
        }
        for (int x = 0; x < board.get_width(); ++x) {
            if (x > 0) {
                oss << ' ';
            }
            oss << TokenUtils::token_from_cell(board.get_at(x, y));
        }
    }
    return oss.str();
}
