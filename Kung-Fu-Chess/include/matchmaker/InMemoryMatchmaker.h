#pragma once

#include <mutex>
#include <string>
#include <unordered_map>

#include "allocator/InstanceDirectory.h"
#include "lobby/MatchmakingQueue.h"
#include "matchmaker/Matchmaker.h"

// Wraps today's exact local MatchmakingQueue + GameAllocator::choose_instance behavior
// behind the Matchmaker interface, so single-instance semantics are provably unchanged
// when LobbyCoordinator is later wired through this interface instead of owning a
// MatchmakingQueue directly. Also the fast, no-Redis-needed fake for any test exercising
// that call site -- InMemoryAccountStore/InMemoryInstanceDirectory's exact precedent.
class InMemoryMatchmaker : public Matchmaker {
public:
    InMemoryMatchmaker(InstanceDirectory& instances, int capacity_per_instance);

    void tick(int milliseconds) override;

    std::optional<int> enqueue(int account_id, int rating) override;

    std::optional<MatchedInstance> poll(int account_id) override;

    bool cancel(int account_id) override;

    std::optional<long long> waiting_ms(int account_id) const override;

private:
    struct InstancePlacement {
        std::optional<std::string> instance_id;
        std::optional<std::string> host;
        std::optional<uint16_t> port;
    };

    // Resolves (and caches, keyed by room_code) which live instance should host a newly
    // formed room, so every account paired into it gets an identical answer regardless of
    // which one asks first.
    InstancePlacement resolve_placement(const std::string& room_code);

    MatchmakingQueue queue_;
    InstanceDirectory& instances_;
    int capacity_per_instance_;
    std::unordered_map<std::string, InstancePlacement> room_placements_;
    mutable std::mutex mutex_;
};
