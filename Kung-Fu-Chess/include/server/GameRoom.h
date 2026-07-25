#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/Controller.h"
#include "engine/GameEngine.h"
#include "engine/GameSnapshot.h"
#include "board/Types.h"

using ConnectionId = uint64_t;

// A connection currently attached to a GameRoom, player or spectator.
struct Member {
    ConnectionId id;
    std::optional<Color> color; // nullopt = spectator
    int account_id;
};

// Which color seats are currently taken.
struct SeatOccupancy {
    bool white_occupied;
    bool black_occupied;
};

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

    // Applies line on behalf of whichever member id is, looked up in this room's own
    // membership. Same spectator-drop policy as the color-based overload -- an id
    // that isn't currently a member (never added, or already removed) is treated the
    // same as a spectator: no color to act as, so the line is dropped.
    void apply_command(ConnectionId id, const std::string& line);

    GameSnapshot snapshot() const;

    // Adds id as a member with the given color/account_id, or overwrites its
    // color/account_id in place if id is already a member.
    void add_member(ConnectionId id, std::optional<Color> color, int account_id);

    // Removes id from the room; a no-op if id isn't currently a member.
    void remove_member(ConnectionId id);

    // Snapshot of every current member, players and spectators alike.
    std::vector<Member> members() const;

    // Which color seats are currently taken by a member.
    SeatOccupancy seat_occupancy() const;

private:
    // Caller must already hold mutex_.
    void apply_command_locked(const std::string& line, std::optional<Color> acting_color);

    Controller controller_;
    mutable std::mutex mutex_;
    std::unordered_map<ConnectionId, Member> members_;
};
