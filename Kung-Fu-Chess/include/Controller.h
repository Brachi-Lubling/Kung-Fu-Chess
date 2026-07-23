#pragma once

#include <iostream>
#include <optional>

#include "GameEngine.h"
#include "Position.h"

class Controller {
public:
    explicit Controller(Board board, long long move_ms_per_cell = GameEngine::kDefaultMoveMsPerCell);

    // cell must be within the board; an out-of-range cell throws std::out_of_range
    // (propagated from Board), same as any other board access. Callers that don't
    // already guarantee a valid cell (e.g. untrusted network input) must catch it.
    void click(Position cell);
    void jump(Position cell);

    // Cancels an active selection; a no-op if nothing is selected. The board-cell
    // API has no notion of "outside the board" (that's a UI/pixel concept), so this
    // is how a click that misses the board is expressed here.
    void deselect();

    void wait(int milliseconds);

    // Pieces mid-move still show at their origin.
    void print(std::ostream& out) const;

    bool has_selection() const { return selected_.has_value(); }
    std::optional<Position> selected() const { return selected_; }
    bool game_over() const { return engine_.game_over(); }
    GameSnapshot snapshot() const;
    const std::vector<MoveRecord>& move_history() const { return engine_.move_history(); }

    // For callers (e.g. the UI's pixel-to-cell mapping) that need the board's
    // extent; Controller itself has no notion of pixels.
    int width() const { return engine_.width(); }
    int height() const { return engine_.height(); }

private:
    GameEngine engine_;
    std::optional<Position> selected_;

    // False only when the selected cell was stale; caller retries as a fresh click.
    bool handle_click_with_selection(Position cell, std::optional<Color> clicked_color, bool clicked_cell_is_selectable);
};
