#pragma once

#include <optional>
#include <string>

#include "board/Position.h"

// A typed, transport-agnostic player intent: the shared vocabulary between the UI (which
// turns raw mouse input into intents) and the engine (which applies them). Callers build
// and read a Command using plain ints -- Position is an internal detail, never something
// the caller constructs. Carries board cells only -- pixel-to-cell mapping is the UI's
// job (BoardMapper), never the engine's.
class Command {
public:
    enum class Kind {
        click,
        jump,
        deselect // the UI's stand-in for "the click missed the board"
    };

    static Command click(int i, int j);
    static Command jump(int i, int j);
    static Command deselect();

    // Wire encoding: "click <i> <j>", "jump <i> <j>", "deselect".
    std::string to_line() const;

    // Inverse of to_line(); nullopt for anything malformed or unrecognized (same
    // ignore-don't-throw policy as the untrusted-input parsing it replaces).
    static std::optional<Command> from_line(const std::string& line);

    Kind kind() const { return kind_; }

    // Populated for click/jump; nullopt for deselect.
    std::optional<Position> cell() const { return cell_; }

    bool operator==(const Command& other) const;

private:
    Command(Kind kind, std::optional<Position> cell);

    Kind kind_;
    std::optional<Position> cell_;
};
