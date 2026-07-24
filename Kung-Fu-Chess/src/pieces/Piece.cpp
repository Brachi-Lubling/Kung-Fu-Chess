#include "pieces/Piece.h"

#include <cstdlib>

#include "board/RuleEngine.h"

bool Piece::legal_if_shape_matches(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const {
    if (has_blockers(start_x, start_y, dest_x, dest_y, board)) {
        return false;
    }
    return !RuleEngine::captures_own_color(start_x, start_y, dest_x, dest_y, board);
}

int Piece::abs_diff(int a, int b) {
    return std::abs(a - b);
}

bool Piece::is_straight_line(int dx, int dy) {
    return (dx == 0) != (dy == 0);
}

bool Piece::is_diagonal_line(int dx, int dy) {
    return dx != 0 && dx == dy;
}
