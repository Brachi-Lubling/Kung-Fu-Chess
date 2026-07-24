#pragma once

#include <optional>
#include <string>
#include <vector>

#include "board/Types.h"

class TokenUtils {
public:
    // Splits a line into whitespace-separated tokens.
    static std::vector<std::string> tokenize(const std::string& line);

    // e.g. {Color::w, PieceType::P} -> "wP"; nullopt -> ".".
    static std::string token_from_cell(const std::optional<Cell>& cell);

    // The single source of truth for Color/PieceType <-> wire-letter conversion,
    // used by every text and JSON protocol in this codebase.
    static char char_from_color(Color color);
    static std::optional<Color> color_from_char(char c);

    static char char_from_piece_type(PieceType type);
    static std::optional<PieceType> piece_type_from_char(char c);
};
