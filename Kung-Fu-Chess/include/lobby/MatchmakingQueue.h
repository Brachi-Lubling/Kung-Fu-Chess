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

class MatchmakingQueue {
public:
    void tick(int milliseconds);

    std::optional<int> enqueue(int account_id, int rating);

    std::optional<Match> poll(int account_id);

    bool cancel(int account_id);

    std::optional<long long> waiting_ms(int account_id) const;

private:
    struct WaitingEntry {
        int account_id;
        long long enqueued_at_ms;
        int rating;
    };

    std::vector<WaitingEntry> waiting_;
    std::unordered_map<int, Match> pending_matches_;
    long long clock_ms_ = 0;
    mutable std::mutex mutex_;
};
