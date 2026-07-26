#pragma once

#include <iostream>
#include <optional>

#include "board/Board.h"
#include "Constants.h"
#include "engine/GameSnapshot.h"
#include "engine/RealTimeArbiter.h"

class GameEngine {
public:
    static constexpr long long kCooldownMs = constants::kCooldownMs;
    static constexpr long long kDefaultMoveMsPerCell = constants::kDefaultMoveMsPerCell;
    static constexpr long long kJumpDurationMs = constants::kJumpDurationMs;

    explicit GameEngine(Board board, long long move_ms_per_cell = kDefaultMoveMsPerCell);

    bool request_move(Position start, Position dest);
    bool request_jump(Position cell);

    void wait(int milliseconds);
    void forfeit(Color winner);

    void print(std::ostream& out) const;

    long long clock_ms() const { return arbiter_.clock_ms(); }
    bool game_over() const { return game_over_; }
    std::optional<Color> winner() const { return winner_; }

    int width() const { return board_.get_width(); }
    int height() const { return board_.get_height(); }

    bool is_selectable(Position cell) const;

    std::optional<Color> color_at(Position cell) const;

    GameSnapshot snapshot() const;

    const std::vector<MoveRecord>& move_history() const { return move_history_; }

private:
    Board board_;
    RealTimeArbiter arbiter_;
    bool game_over_ = false;
    std::optional<Color> winner_;
    std::vector<MoveRecord> move_history_;
};
