#pragma once

#include <mutex>
#include <optional>
#include <string>

#include "Controller.h"
#include "GameEngine.h"
#include "GameSnapshot.h"
#include "Types.h"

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
    // spectator (claim_seat() returned std::nullopt for that connection), in
    // which case the line is dropped without being applied at all.
    void apply_command(const std::string& line, std::optional<Color> acting_color);

    GameSnapshot snapshot() const;

    // Assigns this room's next open seat in arrival order: white first, then
    // black, then std::nullopt (spectator) forever after. Independent of any
    // connection concept -- GameServer maps the result to a caller.
    std::optional<Color> claim_seat();

private:
    Controller controller_;
    mutable std::mutex mutex_;
    bool white_claimed_ = false;
    bool black_claimed_ = false;
};
