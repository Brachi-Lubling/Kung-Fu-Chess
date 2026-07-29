#include "lobby/LobbyCommand.h"

#include <algorithm>
#include <cctype>

#include "protocol/ProtocolTokens.h"
#include "protocol/TokenUtils.h"

namespace {

std::string to_upper(const std::string& text) {
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
                    [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return result;
}

}

LobbyCommand::LobbyCommand(Kind kind, std::optional<std::string> room_code)
    : kind_(kind), room_code_(std::move(room_code)) {
}

LobbyCommand LobbyCommand::play() {
    return LobbyCommand(Kind::play, std::nullopt);
}

LobbyCommand LobbyCommand::watch(const std::string& room_code) {
    return LobbyCommand(Kind::watch, to_upper(room_code));
}

LobbyCommand LobbyCommand::resume(const std::string& room_code) {
    return LobbyCommand(Kind::resume, to_upper(room_code));
}

std::string LobbyCommand::to_line() const {
    switch (kind_) {
        case Kind::watch:
            return protocol_tokens::kWatch + " " + *room_code_;
        case Kind::resume:
            return protocol_tokens::kResume + " " + *room_code_;
        case Kind::play:
            break;
    }
    return protocol_tokens::kPlay;
}

std::optional<LobbyCommand> LobbyCommand::from_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return std::nullopt;
    }

    if (tokens[0] == protocol_tokens::kPlay && tokens.size() == 1) {
        return LobbyCommand::play();
    }

    if (tokens[0] == protocol_tokens::kWatch && tokens.size() == 2) {
        return LobbyCommand::watch(tokens[1]);
    }

    if (tokens[0] == protocol_tokens::kResume && tokens.size() == 2) {
        return LobbyCommand::resume(tokens[1]);
    }

    return std::nullopt;
}

LobbyCommand::Kind LobbyCommand::kind() const {
    return kind_;
}

std::optional<std::string> LobbyCommand::room_code() const {
    return room_code_;
}

bool LobbyCommand::operator==(const LobbyCommand& other) const {
    return kind_ == other.kind_ && room_code_ == other.room_code_;
}
