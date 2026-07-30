#pragma once

#include <optional>
#include <string>

// The Shard -> Matchmaker-service leg of MatchmakingQueue's public API (enqueue/poll/
// cancel/waiting_ms), carried as the payload of a RedisRequestClient/RedisRequestServer
// RPC call -- same shape as AccountQuery for AccountStore's rating leg.
class MatchmakingQuery {
public:
    enum class Kind {
        enqueue,
        poll,
        cancel,
        waiting_ms
    };

    static MatchmakingQuery enqueue(int account_id, int rating);
    static MatchmakingQuery poll(int account_id);
    static MatchmakingQuery cancel(int account_id);
    static MatchmakingQuery waiting_ms(int account_id);

    std::string to_line() const;

    static std::optional<MatchmakingQuery> from_line(const std::string& line);

    Kind kind() const { return kind_; }
    int account_id() const { return account_id_; }

    // Only meaningful for Kind::enqueue.
    std::optional<int> rating() const { return rating_; }

    bool operator==(const MatchmakingQuery& other) const;

private:
    MatchmakingQuery(Kind kind, int account_id, std::optional<int> rating);

    Kind kind_;
    int account_id_;
    std::optional<int> rating_;
};
