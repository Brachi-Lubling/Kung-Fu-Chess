#pragma once

#include "pieces/Piece.h"

class Knight : public Piece {
public:
    bool is_available_move(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const override;
    bool has_blockers(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const override;
    bool can_pass_through_units() const override;
};
