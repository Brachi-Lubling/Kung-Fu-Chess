#pragma once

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
        timeout
    };

    static LobbyReply searching();
    static LobbyReply matched(const std::string& room_code, Color color);
    static LobbyReply watch_joined(const std::string& room_code, bool white_occupied, bool black_occupied);
    static LobbyReply watch_fail(const std::string& reason);
    static LobbyReply timeout();

    std::string to_line() const;

    static std::optional<LobbyReply> from_line(const std::string& line);

    Kind kind() const;

    std::optional<std::string> room_code() const;

    std::optional<Color> color() const;

    std::optional<bool> white_occupied() const;
    std::optional<bool> black_occupied() const;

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
