#pragma once

// JSON serialization hooks for GameSnapshot and its nested types, used by the server's
// outbound broadcast (to_json) and by clients deserializing it (from_json). Kept out of
// GameSnapshot.h/Position.h/Types.h so that <nlohmann/json.hpp> doesn't get pulled into
// every translation unit that includes those widely-shared headers. ADL only needs
// to_json/from_json declared in a header included before the call site, in the type's
// namespace (global here) - they don't need to live beside the struct definition.

#include <nlohmann/json.hpp>

#include "GameSnapshot.h"
#include "Position.h"
#include "Types.h"

NLOHMANN_JSON_SERIALIZE_ENUM(Color, {
    { Color::w, "w" },
    { Color::b, "b" },
})

NLOHMANN_JSON_SERIALIZE_ENUM(PieceType, {
    { PieceType::K, "K" },
    { PieceType::Q, "Q" },
    { PieceType::R, "R" },
    { PieceType::B, "B" },
    { PieceType::N, "N" },
    { PieceType::P, "P" },
})

NLOHMANN_JSON_SERIALIZE_ENUM(PieceState, {
    { PieceState::idle, "idle" },
    { PieceState::move, "move" },
    { PieceState::jump, "jump" },
    { PieceState::short_rest, "short_rest" },
    { PieceState::long_rest, "long_rest" },
})

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Position, x, y)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PixelPosition, x, y)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PieceSnapshot, type, color, pixels_location, target_pixels_location, progress, state, cooldown_progress)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MoveRecord, type, color, source, destination)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(GameSnapshot, board_width, board_height, pieces, is_game_over, score_w, score_b, move_history, selected_w, selected_b)
