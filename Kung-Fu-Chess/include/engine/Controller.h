#pragma once

#include <iostream>
#include <optional>

#include "engine/GameEngine.h"
#include "board/Position.h"
#include "board/Types.h"

class Controller {
public:
    explicit Controller(Board board, long long move_ms_per_cell = GameEngine::kDefaultMoveMsPerCell);

    // cell must be within the board; an out-of-range cell throws std::out_of_range
    // (propagated from Board), same as any other board access. Callers that don't
    // already guarantee a valid cell (e.g. untrusted network input) must catch it.
    // acting_color is whose selection this click/jump applies to; white and black each
    // hold an independent selection cursor. A fresh selection (no pending selection for
    // acting_color) only takes if the clicked piece belongs to acting_color.
    void click(Position cell, Color acting_color);
    void jump(Position cell, Color acting_color);

    // Cancels acting_color's active selection; a no-op if nothing is selected for it.
    // The board-cell API has no notion of "outside the board" (that's a UI/pixel
    // concept), so this is how a click that misses the board is expressed here.
    void deselect(Color acting_color);

    void wait(int milliseconds);

    // Pieces mid-move still show at their origin.
    void print(std::ostream& out) const;

    bool has_selection(Color acting_color) const { return selected_for(acting_color).has_value(); }
    std::optional<Position> selected(Color acting_color) const { return selected_for(acting_color); }
    bool game_over() const { return engine_.game_over(); }
    GameSnapshot snapshot() const;
    const std::vector<MoveRecord>& move_history() const { return engine_.move_history(); }

    // For callers (e.g. the UI's pixel-to-cell mapping) that need the board's
    // extent; Controller itself has no notion of pixels.
    int width() const { return engine_.width(); }
    int height() const { return engine_.height(); }

private:
    GameEngine engine_;
    std::optional<Position> selected_w_;
    std::optional<Position> selected_b_;

    // Selection is otherwise per-actor (see class comment); this is the single
    // point that maps a color to its own selection cursor.
    std::optional<Position>& selected_for(Color color) { return color == Color::w ? selected_w_ : selected_b_; }
    const std::optional<Position>& selected_for(Color color) const { return color == Color::w ? selected_w_ : selected_b_; }

    // False only when the selected cell was stale; caller retries as a fresh click.
    bool handle_click_with_selection(Position cell, Color acting_color, std::optional<Color> clicked_color, bool clicked_cell_is_selectable);
};
