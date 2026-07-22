#include "Command.h"

Command::Command(Kind kind, std::optional<Position> cell) : kind_(kind), cell_(cell) {
}

Command Command::click(Position cell) {
    return Command(Kind::click, cell);
}

Command Command::jump(Position cell) {
    return Command(Kind::jump, cell);
}

Command Command::deselect() {
    return Command(Kind::deselect, std::nullopt);
}

bool Command::operator==(const Command& other) const {
    return kind_ == other.kind_ && cell_ == other.cell_;
}
