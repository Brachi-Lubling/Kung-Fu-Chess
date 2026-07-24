#include "protocol/Command.h"

#include "protocol/TokenUtils.h"

Command::Command(Kind kind, std::optional<Position> cell) : kind_(kind), cell_(cell) {
}

Command Command::click(int i, int j) {
    return Command(Kind::click, Position{ i, j });
}

Command Command::jump(int i, int j) {
    return Command(Kind::jump, Position{ i, j });
}

Command Command::deselect() {
    return Command(Kind::deselect, std::nullopt);
}

std::string Command::to_line() const {
    switch (kind_) {
        case Kind::click:
            return "click " + std::to_string(cell_->x) + " " + std::to_string(cell_->y);
        case Kind::jump:
            return "jump " + std::to_string(cell_->x) + " " + std::to_string(cell_->y);
        case Kind::deselect:
            return "deselect";
    }
    return "deselect"; // unreachable; silences a missing-return warning
}

std::optional<Command> Command::from_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return std::nullopt;
    }

    if (tokens[0] == "deselect" && tokens.size() == 1) {
        return Command::deselect();
    }

    if ((tokens[0] == "click" || tokens[0] == "jump") && tokens.size() == 3) {
        try {
            int i = std::stoi(tokens[1]);
            int j = std::stoi(tokens[2]);
            return tokens[0] == "click" ? Command::click(i, j) : Command::jump(i, j);
        } catch (const std::exception&) {
            return std::nullopt; // non-numeric coordinates
        }
    }

    return std::nullopt;
}

bool Command::operator==(const Command& other) const {
    return kind_ == other.kind_ && cell_ == other.cell_;
}
