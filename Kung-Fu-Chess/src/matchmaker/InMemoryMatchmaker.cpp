#include "matchmaker/InMemoryMatchmaker.h"

#include <algorithm>

#include "allocator/GameAllocator.h"

InMemoryMatchmaker::InMemoryMatchmaker(InstanceDirectory& instances, int capacity_per_instance)
    : instances_(instances), capacity_per_instance_(capacity_per_instance) {
}

void InMemoryMatchmaker::tick(int milliseconds) {
    queue_.tick(milliseconds);
}

EnqueueOutcome InMemoryMatchmaker::enqueue(int account_id, int rating) {
    std::optional<int> paired_account_id = queue_.enqueue(account_id, rating);
    // If this call completed a pairing, this account's own match is already known --
    // resolve and return it now instead of requiring a separate poll(account_id) call,
    // which would otherwise find nothing (there's nothing left for it to discover).
    return EnqueueOutcome{ poll(account_id), paired_account_id };
}

std::optional<MatchedInstance> InMemoryMatchmaker::poll(int account_id) {
    std::optional<Match> match = queue_.poll(account_id);
    if (!match) {
        return std::nullopt;
    }

    const InstancePlacement placement = resolve_placement(match->room_code);
    return MatchedInstance{ match->room_code, match->color, placement.instance_id, placement.host, placement.port };
}

bool InMemoryMatchmaker::cancel(int account_id) {
    return queue_.cancel(account_id);
}

std::optional<long long> InMemoryMatchmaker::waiting_ms(int account_id) const {
    return queue_.waiting_ms(account_id);
}

InMemoryMatchmaker::InstancePlacement InMemoryMatchmaker::resolve_placement(const std::string& room_code) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto cached = room_placements_.find(room_code);
    if (cached != room_placements_.end()) {
        return cached->second;
    }

    const std::vector<InstanceLoad> live_instances = instances_.live_instances();
    std::optional<std::string> chosen = GameAllocator::choose_instance(live_instances, capacity_per_instance_);

    InstancePlacement placement;
    if (chosen) {
        auto instance = std::find_if(live_instances.begin(), live_instances.end(),
                                      [&](const InstanceLoad& load) { return load.instance_id == *chosen; });
        if (instance != live_instances.end()) {
            placement = InstancePlacement{ instance->instance_id, instance->host, instance->port };
        }
    }

    room_placements_.emplace(room_code, placement);
    return placement;
}
