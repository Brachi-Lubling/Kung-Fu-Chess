#pragma once

#include <optional>
#include <string>
#include <vector>

struct ShardLoad {
    std::string shard_id;
    int active_rooms;
};

class GameAllocator {
public:
    static std::optional<std::string> choose_shard(
        const std::vector<ShardLoad>& live_shards, int capacity_per_shard);
};
