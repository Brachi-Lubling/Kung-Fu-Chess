#include "pieces/King.h"

bool King::has_blockers(int, int, int, int, const Board&) const {
    return false; // a king only ever moves one cell; nothing can be "between"
}

bool King::is_available_move(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const {
    int dx = abs_diff(start_x, dest_x);
    int dy = abs_diff(start_y, dest_y);
    if (!((dx != 0 || dy != 0) && dx <= 1 && dy <= 1)) {
        return false;
    }
    return legal_if_shape_matches(start_x, start_y, dest_x, dest_y, board);
}
