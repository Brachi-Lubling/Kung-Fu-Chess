#pragma once

#include <optional>
#include <string>

#include "board/Types.h"

// The server's reply stream for one connection's lobby intent -- transport-agnostic, not
// a broadcast. Covers the immediate ack for a queued "play" request as well as the later
// outcomes (matched/timeout) and the synchronous outcomes of a "watch" request.
class LobbyReply {
public:
    enum class Kind {
        searching,    // immediate ack that a "play" request was queued
        matched,      // a Play request found an opponent
        watch_joined, // a Watch request successfully joined a room
        watch_fail,   // a Watch request's room code didn't resolve
        timeout       // a Play request waited past the matchmaking timeout
    };

    static LobbyReply searching();
    static LobbyReply matched(const std::string& room_code, Color color);
    static LobbyReply watch_joined(const std::string& room_code, bool white_occupied, bool black_occupied);
    static LobbyReply watch_fail(const std::string& reason);
    static LobbyReply timeout();

    // Wire encoding:
    //   "lobby_searching"
    //   "lobby_matched <room_code> <w|b>"
    //   "lobby_watch_joined <room_code> <0|1> <0|1>"  (white_occupied, black_occupied)
    //   "lobby_watch_fail <reason>"
    //   "lobby_timeout"
    std::string to_line() const;

    // Inverse of to_line(); nullopt for anything malformed or unrecognized, same
    // ignore-don't-throw policy as Command::from_line/AuthReply::from_line.
    static std::optional<LobbyReply> from_line(const std::string& line);

    Kind kind() const;

    // Populated for matched/watch_joined; nullopt otherwise.
    std::optional<std::string> room_code() const;

    // Populated for matched; nullopt otherwise.
    std::optional<Color> color() const;

    // Populated for watch_joined; nullopt otherwise.
    std::optional<bool> white_occupied() const;
    std::optional<bool> black_occupied() const;

    // Populated for watch_fail; nullopt otherwise.
    std::optional<std::string> reason() const;

    bool operator==(const LobbyReply& other) const;

private:
    LobbyReply(Kind kind, std::optional<std::string> room_code, std::optional<Color> color,
               std::optional<bool> white_occupied, std::optional<bool> black_occupied,
               std::optional<std::string> reason);

    Kind kind_;
    std::optional<std::string> room_code_;
    std::optional<Color> color_;
    std::optional<bool> white_occupied_;
    std::optional<bool> black_occupied_;
    std::optional<std::string> reason_;
};
