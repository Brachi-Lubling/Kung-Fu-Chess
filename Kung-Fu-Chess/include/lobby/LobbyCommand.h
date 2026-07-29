#pragma once

#include <optional>
#include <string>

class LobbyCommand {
public:
    enum class Kind {
        play,
        watch,
        resume
    };

    static LobbyCommand play();
    static LobbyCommand watch(const std::string& room_code);
    // Sent by a client that just followed a redirect, to claim the seat a
    // MatchHandoffStore entry already reserved for it on this instance.
    static LobbyCommand resume(const std::string& room_code);

    std::string to_line() const;

    static std::optional<LobbyCommand> from_line(const std::string& line);

    Kind kind() const;

    std::optional<std::string> room_code() const;

    bool operator==(const LobbyCommand& other) const;

private:
    LobbyCommand(Kind kind, std::optional<std::string> room_code);

    Kind kind_;
    std::optional<std::string> room_code_;
};
