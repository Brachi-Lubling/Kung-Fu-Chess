#pragma once

#include <optional>
#include <string>

#include "board/Position.h"

class Command {
public:
    enum class Kind {
        click,
        jump,
        deselect
    };

    static Command click(int i, int j);
    static Command jump(int i, int j);
    static Command deselect();

    std::string to_line() const;

    static std::optional<Command> from_line(const std::string& line);

    Kind kind() const { return kind_; }

    std::optional<Position> cell() const { return cell_; }

    bool operator==(const Command& other) const;

private:
    Command(Kind kind, std::optional<Position> cell);

    Kind kind_;
    std::optional<Position> cell_;
};
