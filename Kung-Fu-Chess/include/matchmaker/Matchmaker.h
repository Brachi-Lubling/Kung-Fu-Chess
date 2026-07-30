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

// enqueue()'s result. A completing enqueue call already knows the calling account's own
// match (whoever completes the pairing can resolve it immediately, without a second
// round trip) -- own_outcome carries it directly instead of forcing the caller to poll()
// for itself afterward. own_outcome is nullopt exactly when no pairing formed yet (this
// account is now waiting); paired_account_id is set iff own_outcome is set.
struct EnqueueOutcome {
    std::optional<MatchedInstance> own_outcome;
    std::optional<int> paired_account_id;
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

    // Enqueues account_id. If this call itself completes a pairing with someone already
    // waiting, resolves and returns this account's own outcome immediately (see
    // EnqueueOutcome). If not, this account is now waiting -- discover its match later via
    // poll(). A caller must NOT also call poll(account_id) right after a completing
    // enqueue() -- the match it would return was already consumed and returned here.
    virtual EnqueueOutcome enqueue(int account_id, int rating) = 0;

    // For an account already waiting (its own enqueue() call returned a nullopt
    // own_outcome): has ANOTHER account's enqueue() call paired with it since? Consumes
    // the match once, like MatchmakingQueue::poll. nullopt: not matched yet.
    virtual std::optional<MatchedInstance> poll(int account_id) = 0;

    // Mirrors MatchmakingQueue::cancel exactly.
    virtual bool cancel(int account_id) = 0;

    // Mirrors MatchmakingQueue::waiting_ms exactly.
    virtual std::optional<long long> waiting_ms(int account_id) const = 0;
};
