#include "protocol/Command.h"

#include "protocol/ProtocolTokens.h"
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
    const std::string cell = cell_ ? std::to_string(cell_->x) + " " + std::to_string(cell_->y) : "";
    switch (kind_) {
        case Kind::click:
            return protocol_tokens::kClick + " " + cell;
        case Kind::jump:
            return protocol_tokens::kJump + " " + cell;
        case Kind::deselect:
            break;
    }
    return protocol_tokens::kDeselect;
}

std::optional<Command> Command::from_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return std::nullopt;
    }

    if (tokens[0] == protocol_tokens::kDeselect && tokens.size() == 1) {
        return Command::deselect();
    }

    if ((tokens[0] == protocol_tokens::kClick || tokens[0] == protocol_tokens::kJump) && tokens.size() == 3) {
        try {
            int i = std::stoi(tokens[1]);
            int j = std::stoi(tokens[2]);
            return tokens[0] == protocol_tokens::kClick ? Command::click(i, j) : Command::jump(i, j);
        } catch (const std::exception&) {
            return std::nullopt;
        }
    }

    return std::nullopt;
}

bool Command::operator==(const Command& other) const {
    return kind_ == other.kind_ && cell_ == other.cell_;
}
