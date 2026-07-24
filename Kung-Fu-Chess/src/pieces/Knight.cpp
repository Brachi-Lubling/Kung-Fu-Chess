#include "pieces/Knight.h"

bool Knight::has_blockers(int, int, int, int, const Board&) const {
    return false; // knights jump over any piece in between
}

bool Knight::can_pass_through_units() const {
    return true;
}

bool Knight::is_available_move(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const {
    int dx = abs_diff(start_x, dest_x);
    int dy = abs_diff(start_y, dest_y);
    if (!((dx == 1 && dy == 2) || (dx == 2 && dy == 1))) {
        return false;
    }
    return legal_if_shape_matches(start_x, start_y, dest_x, dest_y, board);
}
