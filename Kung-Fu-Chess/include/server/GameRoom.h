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

struct Member {
    ConnectionId id;
    std::optional<Color> color;
    int account_id;
    bool disconnected = false;
    long long disconnected_at_ms = 0;
};

struct SeatOccupancy {
    bool white_occupied;
    bool black_occupied;
};

class GameRoom {
public:
    explicit GameRoom(Board board, long long move_ms_per_cell = GameEngine::kDefaultMoveMsPerCell);

    void tick(int milliseconds);

    void apply_command(const std::string& line, std::optional<Color> acting_color);

    void apply_command(ConnectionId id, const std::string& line);

    GameSnapshot snapshot() const;

    void add_member(ConnectionId id, std::optional<Color> color, int account_id);

    void remove_member(ConnectionId id);

    void disconnect_member(ConnectionId id);

    std::optional<Color> try_reconnect(ConnectionId new_id, int account_id);

    std::vector<Member> members() const;

    SeatOccupancy seat_occupancy() const;

private:
    void apply_command_locked(const std::string& line, std::optional<Color> acting_color);
    void forfeit_expired_disconnects_locked();

    Controller controller_;
    mutable std::mutex mutex_;
    std::unordered_map<ConnectionId, Member> members_;
    long long clock_ms_ = 0;
};
