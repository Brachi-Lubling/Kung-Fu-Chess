#include "allocator/GameAllocator.h"

std::optional<std::string> GameAllocator::choose_shard(
    const std::vector<ShardLoad>& live_shards, int capacity_per_shard) {
    for (const ShardLoad& shard : live_shards) {
        if (shard.active_rooms < capacity_per_shard) {
            return shard.shard_id;
        }
    }
    return std::nullopt;
}
