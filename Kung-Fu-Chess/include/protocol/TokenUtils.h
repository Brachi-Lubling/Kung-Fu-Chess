#pragma once

#include <optional>
#include <string>
#include <vector>

#include "board/Types.h"

class TokenUtils {
public:
    static std::vector<std::string> tokenize(const std::string& line);

    static std::string token_from_cell(const std::optional<Cell>& cell);

    static char char_from_color(Color color);
    static std::optional<Color> color_from_char(char c);

    static char char_from_piece_type(PieceType type);
    static std::optional<PieceType> piece_type_from_char(char c);
};
