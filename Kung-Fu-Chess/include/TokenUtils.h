#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Types.h"

class TokenUtils {
public:
    // Splits a line into whitespace-separated tokens.
    static std::vector<std::string> tokenize(const std::string& line);

    // e.g. {Color::w, PieceType::P} -> "wP"; nullopt -> ".".
    static std::string token_from_cell(const std::optional<Cell>& cell);
};
