#pragma once

#include <stdexcept>
#include <string>
#include <vector>

#include "board/Board.h"

class ParseError : public std::runtime_error {
public:
    explicit ParseError(const std::string& code) : std::runtime_error(code) {}
};

class Parser {
public:
    static Board parse_board(const std::vector<std::string>& lines);
    static std::string board_to_string(const Board& board);

    // The standard 8x8 chess starting position.
    static Board standard_starting_board();

private:
    static Cell parse_token(const std::string& token);
};
