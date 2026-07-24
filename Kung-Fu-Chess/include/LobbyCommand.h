#pragma once

#include <optional>
#include <string>

// A typed, transport-agnostic lobby intent: a client either asks to be matched into a
// new game (play) or to watch an existing one by its room code (watch).
class LobbyCommand {
public:
    enum class Kind {
        play,
        watch
    };

    static LobbyCommand play();
    static LobbyCommand watch(const std::string& room_code);

    // Wire encoding: "play", "watch <room_code>". watch()'s room_code is upper-cased
    // (matching RoomCodeGenerator's alphabet), both here and in from_line(), so a
    // spectator typing a lowercase code still matches.
    std::string to_line() const;

    // Inverse of to_line(); nullopt for anything malformed or unrecognized, same
    // ignore-don't-throw policy as Command::from_line/AuthCommand::from_line.
    static std::optional<LobbyCommand> from_line(const std::string& line);

    Kind kind() const;

    // Populated for watch; nullopt for play.
    std::optional<std::string> room_code() const;

    bool operator==(const LobbyCommand& other) const;

private:
    LobbyCommand(Kind kind, std::optional<std::string> room_code);

    Kind kind_;
    std::optional<std::string> room_code_;
};
