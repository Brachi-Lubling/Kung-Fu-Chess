#pragma once

// JSON serialization hooks for GameSnapshot and its nested types, used by the server's
// outbound broadcast (to_json) and by clients deserializing it (from_json). Kept out of
// GameSnapshot.h/Position.h/Types.h so that <nlohmann/json.hpp> doesn't get pulled into
// every translation unit that includes those widely-shared headers. ADL only needs
// to_json/from_json declared in a header included before the call site, in the type's
// namespace (global here) - they don't need to live beside the struct definition.

#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

#include "engine/GameSnapshot.h"
#include "board/Position.h"
#include "protocol/TokenUtils.h"
#include "board/Types.h"

// Color/PieceType JSON encoding goes through TokenUtils - the single source of truth for
// the wire letters, shared with the text protocol's Parser/LobbyReply - rather than
// NLOHMANN_JSON_SERIALIZE_ENUM's own independent letter table.
inline void to_json(nlohmann::json& j, const Color& color) {
    j = std::string(1, TokenUtils::char_from_color(color));
}

inline void from_json(const nlohmann::json& j, Color& color) {
    const std::string letter = j.get<std::string>();
    std::optional<Color> parsed = (letter.size() == 1) ? TokenUtils::color_from_char(letter[0]) : std::nullopt;
    if (!parsed.has_value()) {
        throw std::runtime_error("Invalid Color JSON value: " + letter);
    }
    color = *parsed;
}

inline void to_json(nlohmann::json& j, const PieceType& type) {
    j = std::string(1, TokenUtils::char_from_piece_type(type));
}

inline void from_json(const nlohmann::json& j, PieceType& type) {
    const std::string letter = j.get<std::string>();
    std::optional<PieceType> parsed = (letter.size() == 1) ? TokenUtils::piece_type_from_char(letter[0]) : std::nullopt;
    if (!parsed.has_value()) {
        throw std::runtime_error("Invalid PieceType JSON value: " + letter);
    }
    type = *parsed;
}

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
