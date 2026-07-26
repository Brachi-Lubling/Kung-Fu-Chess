#pragma once

#include "board/Position.h"
#include "board/Types.h"

#include <optional>
#include <vector>

struct PixelPosition {
    int x;
    int y;
};

enum class PieceState {
    idle,
    move,
    jump,
    short_rest,
    long_rest
};

struct PieceSnapshot {
    PieceType type;
    Color color;
    PixelPosition pixels_location;
    PixelPosition target_pixels_location;
    double progress;
    PieceState state;
    double cooldown_progress = 0.0;
};

struct MoveRecord {
    PieceType type;
    Color color;
    Position source;
    Position destination;
};

struct GameSnapshot {
    int board_width;
    int board_height;
    std::vector<PieceSnapshot> pieces;
    bool is_game_over;
    std::optional<Color> winner;
    int score_w = 0;
    int score_b = 0;
    std::vector<MoveRecord> move_history;
    std::optional<Position> selected_w;
    std::optional<Position> selected_b;
};
