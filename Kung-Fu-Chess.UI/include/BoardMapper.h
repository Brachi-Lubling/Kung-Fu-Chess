#pragma once

#include <optional>
#include <string>

#include "board/Position.h"

class BoardMapper {
public:
    static std::optional<Position> pixel_to_cell(int pixel_x, int pixel_y, int board_width, int board_height);

    static int engine_to_display_px(int engine_px);

    static std::string cell_to_algebraic(Position cell, int board_height);
};
