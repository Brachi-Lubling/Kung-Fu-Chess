#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "board/Types.h"
#include "engine/GameEngine.h"
#include "server/GameRoom.h"

// Owns every GameRoom, sharded into partition_count independently-locked
// partitions so that N tick-worker threads, each permanently assigned one
// partition index, never contend on a shared lock with each other or with
// whatever thread is creating a room in a DIFFERENT partition. A room's
// partition is decided once, deterministically, from its room_id
// (std::hash<std::string>{}(room_id) % partition_count) at creation time and
// never changes -- rooms live forever (no GC), so no rebalancing is needed.
class RoomRegistry {
public:
    using BoardFactory = std::function<Board()>;

    explicit RoomRegistry(size_t partition_count, BoardFactory board_factory,
                           long long move_ms_per_cell = GameEngine::kDefaultMoveMsPerCell);

    // Returns the existing room for room_id, creating it (via board_factory) if
    // absent. Locks only room_id's own partition, briefly.
    GameRoom& get_or_create(const std::string& room_id);

    // Returns room_id's room, or nullptr if it doesn't exist yet. Never creates.
    // Locks only room_id's own partition, briefly.
    GameRoom* find(const std::string& room_id) const;

    struct Entry {
        std::string room_id;
        GameRoom* room;
    };

    // Every room currently assigned to partition_index (0..partition_count()-1),
    // as {room_id, GameRoom*} pairs. Locks only that partition, only for the
    // duration of the copy -- returned pointers stay valid forever (rooms are
    // heap-allocated and never erased), so callers may use them freely after
    // this returns, without holding any lock.
    std::vector<Entry> rooms_in_partition(size_t partition_index) const;

    size_t partition_count() const;

private:
    size_t partition_for(const std::string& room_id) const;

    struct Partition {
        mutable std::mutex mutex;
        std::unordered_map<std::string, std::unique_ptr<GameRoom>> rooms;
    };

    BoardFactory board_factory_;
    long long move_ms_per_cell_;
    std::vector<std::unique_ptr<Partition>> partitions_;
};
