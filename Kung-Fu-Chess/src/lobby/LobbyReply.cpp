#include "lobby/LobbyReply.h"

#include "protocol/ProtocolTokens.h"
#include "protocol/TokenUtils.h"

namespace {

std::string color_to_token(Color color) {
    return std::string(1, TokenUtils::char_from_color(color));
}

std::optional<Color> color_from_token(const std::string& token) {
    if (token.size() != 1) {
        return std::nullopt;
    }
    return TokenUtils::color_from_char(token[0]);
}

const std::string& occupied_to_token(bool occupied) {
    return occupied ? protocol_tokens::kSeatTaken : protocol_tokens::kSeatFree;
}

std::optional<bool> occupied_from_token(const std::string& token) {
    if (token == protocol_tokens::kSeatFree) {
        return false;
    }
    if (token == protocol_tokens::kSeatTaken) {
        return true;
    }
    return std::nullopt;
}

const std::string& token_from_failure(LobbyReply::WatchFailure failure) {
    switch (failure) {
        case LobbyReply::WatchFailure::room_not_found:
            return protocol_tokens::kRoomNotFound;
        case LobbyReply::WatchFailure::unknown:
            break;
    }
    return protocol_tokens::kUnknown;
}

LobbyReply::WatchFailure failure_from_token(const std::string& token) {
    if (token == protocol_tokens::kRoomNotFound) {
        return LobbyReply::WatchFailure::room_not_found;
    }
    return LobbyReply::WatchFailure::unknown;
}

const std::string& token_from_play_failure(LobbyReply::PlayFailure failure) {
    switch (failure) {
        case LobbyReply::PlayFailure::server_busy:
            return protocol_tokens::kServerBusy;
        case LobbyReply::PlayFailure::unknown:
            break;
    }
    return protocol_tokens::kUnknown;
}

LobbyReply::PlayFailure play_failure_from_token(const std::string& token) {
    if (token == protocol_tokens::kServerBusy) {
        return LobbyReply::PlayFailure::server_busy;
    }
    return LobbyReply::PlayFailure::unknown;
}

std::optional<uint16_t> port_from_token(const std::string& token) {
    try {
        const int parsed = std::stoi(token);
        if (parsed < 1 || parsed > 65535) {
            return std::nullopt;
        }
        return static_cast<uint16_t>(parsed);
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

}

LobbyReply::LobbyReply(Kind kind, std::optional<std::string> room_code, std::optional<Color> color,
                        std::optional<bool> white_occupied, std::optional<bool> black_occupied,
                        std::optional<WatchFailure> reason, std::optional<PlayFailure> play_reason,
                        std::optional<std::string> host, std::optional<uint16_t> port)
    : kind_(kind),
      room_code_(std::move(room_code)),
      color_(color),
      white_occupied_(white_occupied),
      black_occupied_(black_occupied),
      reason_(std::move(reason)),
      play_reason_(std::move(play_reason)),
      host_(std::move(host)),
      port_(port) {
}

LobbyReply LobbyReply::searching() {
    return LobbyReply(Kind::searching, std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                       std::nullopt, std::nullopt, std::nullopt);
}

LobbyReply LobbyReply::matched(const std::string& room_code, Color color) {
    return LobbyReply(Kind::matched, room_code, color, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                       std::nullopt, std::nullopt);
}

LobbyReply LobbyReply::watch_joined(const std::string& room_code, bool white_occupied, bool black_occupied) {
    return LobbyReply(Kind::watch_joined, room_code, std::nullopt, white_occupied, black_occupied, std::nullopt,
                       std::nullopt, std::nullopt, std::nullopt);
}

LobbyReply LobbyReply::watch_fail(WatchFailure reason) {
    return LobbyReply(Kind::watch_fail, std::nullopt, std::nullopt, std::nullopt, std::nullopt, reason, std::nullopt,
                       std::nullopt, std::nullopt);
}

LobbyReply LobbyReply::play_fail(PlayFailure reason) {
    return LobbyReply(Kind::play_fail, std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt, reason,
                       std::nullopt, std::nullopt);
}

LobbyReply LobbyReply::redirect(const std::string& room_code, const std::string& host, uint16_t port) {
    return LobbyReply(Kind::redirect, room_code, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                       std::nullopt, host, port);
}

LobbyReply LobbyReply::timeout() {
    return LobbyReply(Kind::timeout, std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                       std::nullopt, std::nullopt, std::nullopt);
}

std::string LobbyReply::to_line() const {
    switch (kind_) {
        case Kind::searching:
            return protocol_tokens::kLobbySearching;
        case Kind::matched:
            return protocol_tokens::kLobbyMatched + " " + *room_code_ + " " + color_to_token(*color_);
        case Kind::watch_joined:
            return protocol_tokens::kLobbyWatchJoined + " " + *room_code_ + " " +
                   occupied_to_token(*white_occupied_) + " " + occupied_to_token(*black_occupied_);
        case Kind::watch_fail:
            return protocol_tokens::kLobbyWatchFail + " " + token_from_failure(*reason_);
        case Kind::play_fail:
            return protocol_tokens::kLobbyPlayFail + " " + token_from_play_failure(*play_reason_);
        case Kind::redirect:
            return protocol_tokens::kLobbyRedirect + " " + *room_code_ + " " + *host_ + " " +
                   std::to_string(*port_);
        case Kind::timeout:
            break;
    }
    return protocol_tokens::kLobbyTimeout;
}

std::optional<LobbyReply> LobbyReply::from_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return std::nullopt;
    }

    if (tokens[0] == protocol_tokens::kLobbySearching && tokens.size() == 1) {
        return LobbyReply::searching();
    }

    if (tokens[0] == protocol_tokens::kLobbyMatched && tokens.size() == 3) {
        std::optional<Color> color = color_from_token(tokens[2]);
        if (!color.has_value()) {
            return std::nullopt;
        }
        return LobbyReply::matched(tokens[1], *color);
    }

    if (tokens[0] == protocol_tokens::kLobbyWatchJoined && tokens.size() == 4) {
        std::optional<bool> white_occupied = occupied_from_token(tokens[2]);
        std::optional<bool> black_occupied = occupied_from_token(tokens[3]);
        if (!white_occupied.has_value() || !black_occupied.has_value()) {
            return std::nullopt;
        }
        return LobbyReply::watch_joined(tokens[1], *white_occupied, *black_occupied);
    }

    if (tokens[0] == protocol_tokens::kLobbyWatchFail && tokens.size() == 2) {
        return LobbyReply::watch_fail(failure_from_token(tokens[1]));
    }

    if (tokens[0] == protocol_tokens::kLobbyPlayFail && tokens.size() == 2) {
        return LobbyReply::play_fail(play_failure_from_token(tokens[1]));
    }

    if (tokens[0] == protocol_tokens::kLobbyRedirect && tokens.size() == 4) {
        std::optional<uint16_t> port = port_from_token(tokens[3]);
        if (!port.has_value()) {
            return std::nullopt;
        }
        return LobbyReply::redirect(tokens[1], tokens[2], *port);
    }

    if (tokens[0] == protocol_tokens::kLobbyTimeout && tokens.size() == 1) {
        return LobbyReply::timeout();
    }

    return std::nullopt;
}

LobbyReply::Kind LobbyReply::kind() const {
    return kind_;
}

std::optional<std::string> LobbyReply::room_code() const {
    return room_code_;
}

std::optional<Color> LobbyReply::color() const {
    return color_;
}

std::optional<bool> LobbyReply::white_occupied() const {
    return white_occupied_;
}

std::optional<bool> LobbyReply::black_occupied() const {
    return black_occupied_;
}

std::optional<LobbyReply::WatchFailure> LobbyReply::reason() const {
    return reason_;
}

std::optional<LobbyReply::PlayFailure> LobbyReply::play_reason() const {
    return play_reason_;
}

std::optional<std::string> LobbyReply::host() const {
    return host_;
}

std::optional<uint16_t> LobbyReply::port() const {
    return port_;
}

bool LobbyReply::operator==(const LobbyReply& other) const {
    return kind_ == other.kind_ && room_code_ == other.room_code_ && color_ == other.color_ &&
           white_occupied_ == other.white_occupied_ && black_occupied_ == other.black_occupied_ &&
           reason_ == other.reason_ && play_reason_ == other.play_reason_ && host_ == other.host_ &&
           port_ == other.port_;
}
