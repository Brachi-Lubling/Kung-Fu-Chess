#include "pieces/Rook.h"

#include "board/RuleEngine.h"

bool Rook::has_blockers(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const {
    int dx = abs_diff(start_x, dest_x);
    int dy = abs_diff(start_y, dest_y);
    if (!is_straight_line(dx, dy)) {
        return false; // not a straight line; blocking is undefined
    }
    return !RuleEngine::is_path_clear(start_x, start_y, dest_x, dest_y, board);
}

bool Rook::is_available_move(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const {
    int dx = abs_diff(start_x, dest_x);
    int dy = abs_diff(start_y, dest_y);
    if (!is_straight_line(dx, dy)) {
        return false; // no movement, or not aligned on a single axis
    }
    return legal_if_shape_matches(start_x, start_y, dest_x, dest_y, board);
}
