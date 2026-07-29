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

class RoomRegistry {
public:
    using BoardFactory = std::function<Board()>;

    explicit RoomRegistry(size_t partition_count, BoardFactory board_factory,
                           long long move_ms_per_cell = GameEngine::kDefaultMoveMsPerCell);

    GameRoom& get_or_create(const std::string& room_id);

    GameRoom* find(const std::string& room_id) const;

    struct Entry {
        std::string room_id;
        GameRoom* room;
    };

    std::vector<Entry> rooms_in_partition(size_t partition_index) const;

    size_t partition_count() const;

    size_t size() const;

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
