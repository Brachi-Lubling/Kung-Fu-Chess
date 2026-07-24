#include "LobbyReply.h"

#include "TokenUtils.h"

namespace {

// Matches TokenUtils::token_from_cell's Color letter convention (Color::w -> 'w').
std::string color_to_token(Color color) {
    return (color == Color::w) ? "w" : "b";
}

std::optional<Color> color_from_token(const std::string& token) {
    if (token == "w") {
        return Color::w;
    }
    if (token == "b") {
        return Color::b;
    }
    return std::nullopt;
}

std::string occupied_to_token(bool occupied) {
    return occupied ? "1" : "0";
}

std::optional<bool> occupied_from_token(const std::string& token) {
    if (token == "0") {
        return false;
    }
    if (token == "1") {
        return true;
    }
    return std::nullopt;
}

} // namespace

LobbyReply::LobbyReply(Kind kind, std::optional<std::string> room_code, std::optional<Color> color,
                        std::optional<bool> white_occupied, std::optional<bool> black_occupied,
                        std::optional<std::string> reason)
    : kind_(kind),
      room_code_(std::move(room_code)),
      color_(color),
      white_occupied_(white_occupied),
      black_occupied_(black_occupied),
      reason_(std::move(reason)) {
}

LobbyReply LobbyReply::searching() {
    return LobbyReply(Kind::searching, std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt);
}

LobbyReply LobbyReply::matched(const std::string& room_code, Color color) {
    return LobbyReply(Kind::matched, room_code, color, std::nullopt, std::nullopt, std::nullopt);
}

LobbyReply LobbyReply::watch_joined(const std::string& room_code, bool white_occupied, bool black_occupied) {
    return LobbyReply(Kind::watch_joined, room_code, std::nullopt, white_occupied, black_occupied, std::nullopt);
}

LobbyReply LobbyReply::watch_fail(const std::string& reason) {
    return LobbyReply(Kind::watch_fail, std::nullopt, std::nullopt, std::nullopt, std::nullopt, reason);
}

LobbyReply LobbyReply::timeout() {
    return LobbyReply(Kind::timeout, std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt);
}

std::string LobbyReply::to_line() const {
    switch (kind_) {
        case Kind::searching:
            return "lobby_searching";
        case Kind::matched:
            return "lobby_matched " + *room_code_ + " " + color_to_token(*color_);
        case Kind::watch_joined:
            return "lobby_watch_joined " + *room_code_ + " " + occupied_to_token(*white_occupied_) + " " +
                   occupied_to_token(*black_occupied_);
        case Kind::watch_fail:
            return "lobby_watch_fail " + *reason_;
        case Kind::timeout:
            return "lobby_timeout";
    }
    return "lobby_timeout"; // unreachable; silences a missing-return warning
}

std::optional<LobbyReply> LobbyReply::from_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return std::nullopt;
    }

    if (tokens[0] == "lobby_searching" && tokens.size() == 1) {
        return LobbyReply::searching();
    }

    if (tokens[0] == "lobby_matched" && tokens.size() == 3) {
        std::optional<Color> color = color_from_token(tokens[2]);
        if (!color.has_value()) {
            return std::nullopt;
        }
        // Deliberately not re-uppercased: the server is the only sender of this reply,
        // using a room code it already generated in canonical (upper-case) form.
        return LobbyReply::matched(tokens[1], *color);
    }

    if (tokens[0] == "lobby_watch_joined" && tokens.size() == 4) {
        std::optional<bool> white_occupied = occupied_from_token(tokens[2]);
        std::optional<bool> black_occupied = occupied_from_token(tokens[3]);
        if (!white_occupied.has_value() || !black_occupied.has_value()) {
            return std::nullopt;
        }
        return LobbyReply::watch_joined(tokens[1], *white_occupied, *black_occupied);
    }

    if (tokens[0] == "lobby_watch_fail" && tokens.size() == 2) {
        return LobbyReply::watch_fail(tokens[1]);
    }

    if (tokens[0] == "lobby_timeout" && tokens.size() == 1) {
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

std::optional<std::string> LobbyReply::reason() const {
    return reason_;
}

bool LobbyReply::operator==(const LobbyReply& other) const {
    return kind_ == other.kind_ && room_code_ == other.room_code_ && color_ == other.color_ &&
           white_occupied_ == other.white_occupied_ && black_occupied_ == other.black_occupied_ &&
           reason_ == other.reason_;
}
