#pragma once

#include <mutex>
#include <string>
#include <unordered_map>

#include "allocator/InstanceDirectory.h"
#include "lobby/MatchmakingQueue.h"
#include "matchmaker/Matchmaker.h"

class InMemoryMatchmaker : public Matchmaker {
public:
    InMemoryMatchmaker(InstanceDirectory& instances, int capacity_per_instance);

    void tick(int milliseconds) override;

    EnqueueOutcome enqueue(int account_id, int rating) override;

    std::optional<MatchedInstance> poll(int account_id) override;

    bool cancel(int account_id) override;

    std::optional<long long> waiting_ms(int account_id) const override;

private:
    struct InstancePlacement {
        std::optional<std::string> instance_id;
        std::optional<std::string> host;
        std::optional<uint16_t> port;
    };

    InstancePlacement resolve_and_cache_placement(const std::string& room_code);

    MatchmakingQueue queue_;
    InstanceDirectory& instances_;
    int capacity_per_instance_;
    std::unordered_map<std::string, InstancePlacement> room_placements_;
    mutable std::mutex mutex_;
};
