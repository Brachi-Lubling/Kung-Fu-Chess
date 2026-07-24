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

    // A straight line means aligned on exactly one axis (dx==0 xor dy==0); a diagonal
    // line means equal, nonzero displacement on both axes. Shared by Rook/Bishop/Queen,
    // each of whose has_blockers/is_available_move both need the same shape check.
    static bool is_straight_line(int dx, int dy);
    static bool is_diagonal_line(int dx, int dy);
};
