#pragma once

#include "board/Board.h"

class Piece {
public:
    virtual ~Piece() = default;

    virtual bool is_available_move(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const = 0;
    virtual bool has_blockers(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const = 0;
    virtual bool can_pass_through_units() const { return false; }

protected:
    bool legal_if_shape_matches(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const;

    static int abs_diff(int a, int b);

    static bool is_straight_line(int dx, int dy);
    static bool is_diagonal_line(int dx, int dy);
};
