#pragma once

#include <optional>
#include <string>

class LobbyCommand {
public:
    enum class Kind {
        play,
        watch
    };

    static LobbyCommand play();
    static LobbyCommand watch(const std::string& room_code);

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
