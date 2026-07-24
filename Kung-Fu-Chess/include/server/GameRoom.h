#pragma once

#include <mutex>
#include <optional>
#include <string>

#include "engine/Controller.h"
#include "engine/GameEngine.h"
#include "engine/GameSnapshot.h"
#include "board/Types.h"

// Owns exactly one game's state (a Controller) behind its own mutex, so
// GameServer can hold one GameRoom per room without any of them sharing
// locking or state with each other.
class GameRoom {
public:
    explicit GameRoom(Board board, long long move_ms_per_cell = GameEngine::kDefaultMoveMsPerCell);

    // Advances the game clock; the only way time moves forward.
    void tick(int milliseconds);

    // Applies a click/jump line via ClientCommand on behalf of acting_color;
    // malformed or non-click/jump lines (e.g. "wait") are silently ignored,
    // same policy as ClientCommand. acting_color is std::nullopt for a
    // spectator (GameServer assigns no color to a connection that joined via
    // watch), in which case the line is dropped without being applied at all.
    void apply_command(const std::string& line, std::optional<Color> acting_color);

    GameSnapshot snapshot() const;

private:
    Controller controller_;
    mutable std::mutex mutex_;
};
