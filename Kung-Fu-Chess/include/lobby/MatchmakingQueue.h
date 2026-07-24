#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "board/Types.h"

struct Match {
    std::string room_code;
    Color color;
};

// Pairs the next two distinct accounts to enqueue, FIFO, no rating-awareness.
// Pure logic - no threading, no wall-clock reads; time only ever advances via
// tick(), mirroring GameEngine/GameRoom's own clock model, so this stays fully
// deterministic and directly testable. Owns its own mutex (like GameRoom/
// AccountStore) since a later step will call it from a WS handler thread.
class MatchmakingQueue {
public:
    // Advances the wait-clock; the only way time moves forward.
    void tick(int milliseconds);

    // Enqueues account_id as wanting a match. If someone else is already
    // waiting, pairs them immediately (earlier arrival -> Color::w, this one
    // -> Color::b, one shared room code) and stores a Match for BOTH account
    // ids, retrievable via poll(). A duplicate call for an account still
    // waiting refreshes its wait-clock (does not create a second slot). A
    // duplicate call for an account with an unpolled pending match is a
    // silent no-op (never re-enters a matched account into the waiting pool).
    void enqueue(int account_id);

    // Returns and consumes (erase-on-read) this account's pending match, if
    // any. nullopt if still waiting, never enqueued, or already consumed.
    std::optional<Match> poll(int account_id);

    // Removes account_id from the waiting pool. Returns true iff it was
    // actually waiting; false (safe no-op) if never enqueued, already
    // paired-but-unpolled, or already consumed - same convention as
    // AccountStore's not-found cases.
    bool cancel(int account_id);

    // Milliseconds this account has been waiting, if it's currently waiting
    // (not yet paired). nullopt if never enqueued, already paired, or
    // already consumed.
    std::optional<long long> waiting_ms(int account_id) const;

private:
    struct WaitingEntry {
        int account_id;
        long long enqueued_at_ms;
    };

    std::vector<WaitingEntry> waiting_; // size is always 0 or 1
    std::unordered_map<int, Match> pending_matches_;
    long long clock_ms_ = 0;
    mutable std::mutex mutex_;
};
