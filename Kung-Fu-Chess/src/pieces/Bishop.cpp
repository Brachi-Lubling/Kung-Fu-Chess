#include "pieces/Bishop.h"

#include "board/RuleEngine.h"

bool Bishop::has_blockers(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const {
    int dx = abs_diff(start_x, dest_x);
    int dy = abs_diff(start_y, dest_y);
    if (!is_diagonal_line(dx, dy)) {
        return false; // not a diagonal; blocking is undefined
    }
    return !RuleEngine::is_path_clear(start_x, start_y, dest_x, dest_y, board);
}

bool Bishop::is_available_move(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const {
    int dx = abs_diff(start_x, dest_x);
    int dy = abs_diff(start_y, dest_y);
    if (!is_diagonal_line(dx, dy)) {
        return false;
    }
    return legal_if_shape_matches(start_x, start_y, dest_x, dest_y, board);
}
