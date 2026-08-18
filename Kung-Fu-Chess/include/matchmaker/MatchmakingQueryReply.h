#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "board/Types.h"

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

    static MatchmakingQueryReply matched(const std::string& room_code, Color color,
                                          const std::string& instance_id, const std::string& host, uint16_t port,
                                          std::optional<int> paired_account_id = std::nullopt);
    static MatchmakingQueryReply waiting();
    static MatchmakingQueryReply not_found();
    static MatchmakingQueryReply cancelled(bool did_cancel);
    static MatchmakingQueryReply capacity_exhausted(const std::string& room_code, Color color,
                                                     std::optional<int> paired_account_id = std::nullopt);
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
