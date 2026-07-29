#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "board/Types.h"

class LobbyReply {
public:
    enum class Kind {
        searching,
        matched,
        watch_joined,
        watch_fail,
        play_fail,
        redirect,
        timeout
    };

    static LobbyReply searching();
    static LobbyReply matched(const std::string& room_code, Color color);
    static LobbyReply watch_joined(const std::string& room_code, bool white_occupied, bool black_occupied);
    // A failure a peer sent that this build does not know maps to `unknown`, so a newer
    // server can add failures without an older client silently dropping the reply.
    enum class WatchFailure {
        room_not_found,
        unknown
    };

    static LobbyReply watch_fail(WatchFailure reason);

    enum class PlayFailure {
        server_busy,
        unknown
    };

    static LobbyReply play_fail(PlayFailure reason);
    // Tells the client this instance is full but another live instance has room; the
    // client should reconnect to host:port and resend "play" for the same room_code.
    static LobbyReply redirect(const std::string& room_code, const std::string& host, uint16_t port);
    static LobbyReply timeout();

    std::string to_line() const;

    static std::optional<LobbyReply> from_line(const std::string& line);

    Kind kind() const;

    std::optional<std::string> room_code() const;

    std::optional<Color> color() const;

    std::optional<bool> white_occupied() const;
    std::optional<bool> black_occupied() const;

    std::optional<WatchFailure> reason() const;
    std::optional<PlayFailure> play_reason() const;

    std::optional<std::string> host() const;
    std::optional<uint16_t> port() const;

    bool operator==(const LobbyReply& other) const;

private:
    LobbyReply(Kind kind, std::optional<std::string> room_code, std::optional<Color> color,
               std::optional<bool> white_occupied, std::optional<bool> black_occupied,
               std::optional<WatchFailure> reason, std::optional<PlayFailure> play_reason,
               std::optional<std::string> host, std::optional<uint16_t> port);

    Kind kind_;
    std::optional<std::string> room_code_;
    std::optional<Color> color_;
    std::optional<bool> white_occupied_;
    std::optional<bool> black_occupied_;
    std::optional<WatchFailure> reason_;
    std::optional<PlayFailure> play_reason_;
    std::optional<std::string> host_;
    std::optional<uint16_t> port_;
};
