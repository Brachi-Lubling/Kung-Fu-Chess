#pragma once

#include "board/Board.h"

class RuleEngine {
public:
    static bool captures_own_color(int start_x, int start_y, int dest_x, int dest_y, const Board& board);

    static bool is_path_clear(int start_x, int start_y, int dest_x, int dest_y, const Board& board);
};
