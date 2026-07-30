#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "board/Types.h"

// A paired account's own view of a formed match, widened from MatchmakingQueue's own
// `Match` (room_code + color only) to also carry which live instance the room landed on.
// The instance fields are resolved once per room_code -- not once per polling account --
// so both paired accounts get an identical placement even if they ask at different times
// from different Shards. A nullopt instance_id means every live instance was full when
// placement was resolved; callers must fail the match (mirrors
// LobbyCoordinator::handle_play's existing "no target instance found at all" branch)
// rather than treat it as "not matched yet".
struct MatchedInstance {
    std::string room_code;
    Color color;
    std::optional<std::string> instance_id;
    std::optional<std::string> host;
    std::optional<uint16_t> port;
};

// Owns real matchmaking pairing plus which live instance a newly-formed room lands on --
// the two things LobbyCoordinator::handle_play does today by owning a MatchmakingQueue
// directly and separately calling GameAllocator::choose_instance. InMemoryMatchmaker
// (this file's sibling) wraps that exact today's-behavior; RemoteMatchmaker (a later step)
// is the same interface over a real kfc_matchmaker service via RedisRequestClient.
class Matchmaker {
public:
    Matchmaker() = default;
    virtual ~Matchmaker() = default;

    Matchmaker(const Matchmaker&) = delete;
    Matchmaker& operator=(const Matchmaker&) = delete;

    // Mirrors MatchmakingQueue::tick exactly -- advances the clock waiting_ms() reports
    // against. Something must call this periodically in real wall-clock terms, or
    // waiting_ms() stays frozen and no caller can ever detect a real timeout.
    virtual void tick(int milliseconds) = 0;

    // Mirrors MatchmakingQueue::enqueue's own signature exactly: returns the other
    // account's id if this call completed a pairing with someone already waiting.
    virtual std::optional<int> enqueue(int account_id, int rating) = 0;

    // Mirrors MatchmakingQueue::poll (consumes the match once), widened to also resolve
    // instance placement. nullopt: not matched yet.
    virtual std::optional<MatchedInstance> poll(int account_id) = 0;

    // Mirrors MatchmakingQueue::cancel exactly.
    virtual bool cancel(int account_id) = 0;

    // Mirrors MatchmakingQueue::waiting_ms exactly.
    virtual std::optional<long long> waiting_ms(int account_id) const = 0;
};
