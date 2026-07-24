#include "pieces/Pawn.h"

#include <cstdlib>

namespace {

// A pawn's home row, from which it may open with a two-cell move: one cell
// in front of white's own back rank, one cell in front of black's.
int pawn_start_row(Color color, const Board& board) {
    return color == Color::w ? board.get_height() - 2 : 1;
}

} // namespace

bool Pawn::has_blockers(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const {
    std::optional<Cell> start_cell = board.get_at(start_x, start_y);
    if (!start_cell.has_value()) {
        return false;
    }

    int forward = (start_cell->color == Color::w) ? -1 : 1;
    if (dest_x != start_x || dest_y != start_y + 2 * forward || start_y != pawn_start_row(start_cell->color, board)) {
        return false;
    }

    return board.get_at(start_x, start_y + forward).has_value();
}

bool Pawn::is_available_move(int start_x, int start_y, int dest_x, int dest_y, const Board& board) const {
    std::optional<Cell> start_cell = board.get_at(start_x, start_y);
    if (!start_cell.has_value()) {
        return false;
    }

    int dx = dest_x - start_x;
    int dy = dest_y - start_y;
    int forward = (start_cell->color == Color::w) ? -1 : 1; // white moves up (-y), black moves down (+y)

    std::optional<Cell> dest_cell = board.get_at(dest_x, dest_y);

    if (dx == 0 && dy == forward) {
        return !dest_cell.has_value();
    }

    if (dx == 0 && dy == 2 * forward && start_y == pawn_start_row(start_cell->color, board)) {
        return !dest_cell.has_value() && !has_blockers(start_x, start_y, dest_x, dest_y, board);
    }

    if (std::abs(dx) == 1 && dy == forward) {
        return dest_cell.has_value() && dest_cell->color != start_cell->color;
    }

    return false;
}
