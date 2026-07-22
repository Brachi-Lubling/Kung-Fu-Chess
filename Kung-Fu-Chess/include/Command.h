#pragma once

#include <optional>

#include "Position.h"

// A typed, transport-agnostic player intent: the shared vocabulary between the UI (which
// turns raw mouse input into intents) and the engine (which applies them). Carries board
// cells only -- pixel-to-cell mapping is the UI's job (BoardMapper), never the engine's.
class Command {
public:
    enum class Kind {
        click,
        jump,
        deselect // the UI's stand-in for "the click missed the board"
    };

    static Command click(Position cell);
    static Command jump(Position cell);
    static Command deselect();

    Kind kind() const { return kind_; }

    // Populated for click/jump; nullopt for deselect.
    std::optional<Position> cell() const { return cell_; }

    bool operator==(const Command& other) const;

private:
    Command(Kind kind, std::optional<Position> cell);

    Kind kind_;
    std::optional<Position> cell_;
};
