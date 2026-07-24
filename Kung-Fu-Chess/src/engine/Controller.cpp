#include "engine/Controller.h"

Controller::Controller(Board board, long long move_ms_per_cell) : engine_(std::move(board), move_ms_per_cell) {
}

bool Controller::handle_click_with_selection(Position cell, Color acting_color, std::optional<Color> clicked_color, bool clicked_cell_is_selectable) {
    std::optional<Position>& selected = selected_for(acting_color);
    std::optional<Color> selected_color = engine_.color_at(*selected);
    if (!selected_color.has_value()) {
        selected.reset();
        return false;
    }

    if (clicked_cell_is_selectable && clicked_color == selected_color) {
        selected = cell;
        return true;
    }

    engine_.request_move(*selected, cell);
    selected.reset();
    return true;
}

void Controller::click(Position cell, Color acting_color) {
    std::optional<Color> clicked_color = engine_.color_at(cell);
    bool clicked_cell_is_selectable = engine_.is_selectable(cell);

    if (selected_for(acting_color).has_value() && handle_click_with_selection(cell, acting_color, clicked_color, clicked_cell_is_selectable)) {
        return;
    }

    // Starting a fresh selection: only take if the clicked piece is acting_color's own.
    if (clicked_cell_is_selectable && clicked_color == acting_color) {
        selected_for(acting_color) = cell;
    }
}

void Controller::jump(Position cell, Color acting_color) {
    if (engine_.request_jump(cell)) {
        std::optional<Position>& selected = selected_for(acting_color);
        if (selected.has_value() && *selected == cell) {
            selected.reset();
        }
    }
}

void Controller::deselect(Color acting_color) {
    selected_for(acting_color).reset();
}

void Controller::wait(int milliseconds) {
    engine_.wait(milliseconds);
}

void Controller::print(std::ostream& out) const {
    engine_.print(out);
}

// Overlays the controller-owned selection cursor onto the engine's snapshot; GameEngine has no concept of UI selection.
GameSnapshot Controller::snapshot() const {
    GameSnapshot snap = engine_.snapshot();
    snap.selected_w = selected_w_;
    snap.selected_b = selected_b_;
    return snap;
}
