#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "board/Types.h"

// Paired with MatchmakingQuery. One reply class covering all 4 request kinds' outcomes,
// matching LobbyReply's existing convention (kind-conditional optional fields) rather than
// inventing a second shape.
class MatchmakingQueryReply {
public:
    enum class Kind {
        matched,
        waiting,
        not_found,
        cancelled,
        elapsed,
        capacity_exhausted
    };

    // `paired_account_id`: set only when this reply answers an `enqueue` call that itself
    // completed the pairing -- lets the calling Shard check whether that other account
    // happens to be one of its own local sessions and, if so, fetch and notify it in a
    // separate poll() without waiting for that Shard's own tick loop to discover the match.
    // Never set on a `poll` reply -- poll's own caller doesn't need to know who they're
    // paired with beyond room_code/color.
    static MatchmakingQueryReply matched(const std::string& room_code, Color color,
                                          const std::string& instance_id, const std::string& host, uint16_t port,
                                          std::optional<int> paired_account_id = std::nullopt);
    static MatchmakingQueryReply waiting();
    static MatchmakingQueryReply not_found();
    static MatchmakingQueryReply cancelled(bool did_cancel);
    // A pairing formed, but every live instance was full when placement was resolved --
    // mirrors LobbyCoordinator::handle_play's existing "no target instance found at all"
    // branch (today client-visible as play_fail(server_busy)). Still carries room_code and
    // color like matched() does -- a room_code was already generated and each account still
    // has its own color, only the instance fields are absent -- so the domain-level
    // MatchedInstance struct (which always has room_code/color) can be reconstructed on the
    // receiving end. `paired_account_id`: same meaning and same enqueue-only rule as
    // matched()'s.
    static MatchmakingQueryReply capacity_exhausted(const std::string& room_code, Color color,
                                                     std::optional<int> paired_account_id = std::nullopt);
    // nullopt mirrors MatchmakingQueue::waiting_ms's own "not currently waiting" case.
    static MatchmakingQueryReply elapsed(std::optional<long long> waiting_ms);

    std::string to_line() const;

    static std::optional<MatchmakingQueryReply> from_line(const std::string& line);

    Kind kind() const { return kind_; }

    std::optional<std::string> room_code() const { return room_code_; }
    std::optional<Color> color() const { return color_; }
    std::optional<std::string> instance_id() const { return instance_id_; }
    std::optional<std::string> host() const { return host_; }
    std::optional<uint16_t> port() const { return port_; }
    std::optional<bool> did_cancel() const { return did_cancel_; }
    std::optional<long long> waiting_ms() const { return waiting_ms_; }
    std::optional<int> paired_account_id() const { return paired_account_id_; }

    bool operator==(const MatchmakingQueryReply& other) const;

private:
    MatchmakingQueryReply(Kind kind, std::optional<std::string> room_code, std::optional<Color> color,
                           std::optional<std::string> instance_id, std::optional<std::string> host,
                           std::optional<uint16_t> port, std::optional<bool> did_cancel,
                           std::optional<long long> waiting_ms, std::optional<int> paired_account_id);

    Kind kind_;
    std::optional<std::string> room_code_;
    std::optional<Color> color_;
    std::optional<std::string> instance_id_;
    std::optional<std::string> host_;
    std::optional<uint16_t> port_;
    std::optional<bool> did_cancel_;
    std::optional<long long> waiting_ms_;
    std::optional<int> paired_account_id_;
};
