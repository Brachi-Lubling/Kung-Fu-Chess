#pragma once

#include <mutex>
#include <string>

#include "Controller.h"
#include "GameEngine.h"
#include "GameSnapshot.h"

// Owns exactly one game's state (a Controller) behind its own mutex, so
// GameServer can hold one GameRoom per room without any of them sharing
// locking or state with each other.
class GameRoom {
public:
    explicit GameRoom(Board board, long long move_ms_per_cell = GameEngine::kDefaultMoveMsPerCell);

    // Advances the game clock; the only way time moves forward.
    void tick(int milliseconds);

    // Applies a click/jump line via ClientCommand; malformed or non-click/jump
    // lines (e.g. "wait") are silently ignored, same policy as ClientCommand.
    void apply_command(const std::string& line);

    GameSnapshot snapshot() const;

private:
    Controller controller_;
    mutable std::mutex mutex_;
};
