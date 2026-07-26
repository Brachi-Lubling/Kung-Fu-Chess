#pragma once

#include <iostream>
#include <optional>

#include "engine/GameEngine.h"
#include "board/Position.h"
#include "board/Types.h"

class Controller {
public:
    explicit Controller(Board board, long long move_ms_per_cell = GameEngine::kDefaultMoveMsPerCell);

    void click(Position cell, Color acting_color);
    void jump(Position cell, Color acting_color);

    void deselect(Color acting_color);

    void wait(int milliseconds);
    void forfeit(Color winner);

    void print(std::ostream& out) const;

    bool has_selection(Color acting_color) const { return selected_for(acting_color).has_value(); }
    std::optional<Position> selected(Color acting_color) const { return selected_for(acting_color); }
    bool game_over() const { return engine_.game_over(); }
    GameSnapshot snapshot() const;
    const std::vector<MoveRecord>& move_history() const { return engine_.move_history(); }

    int width() const { return engine_.width(); }
    int height() const { return engine_.height(); }

private:
    GameEngine engine_;
    std::optional<Position> selected_w_;
    std::optional<Position> selected_b_;

    std::optional<Position>& selected_for(Color color) { return color == Color::w ? selected_w_ : selected_b_; }
    const std::optional<Position>& selected_for(Color color) const { return color == Color::w ? selected_w_ : selected_b_; }

    bool handle_click_with_selection(Position cell, Color acting_color, std::optional<Color> clicked_color, bool clicked_cell_is_selectable);
};
