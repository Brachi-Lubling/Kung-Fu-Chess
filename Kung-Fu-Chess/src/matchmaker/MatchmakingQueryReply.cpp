#include "matchmaker/MatchmakingQueryReply.h"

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

MatchmakingQueryReply::MatchmakingQueryReply(Kind kind, std::optional<std::string> room_code,
                                              std::optional<Color> color, std::optional<std::string> instance_id,
                                              std::optional<std::string> host, std::optional<uint16_t> port,
                                              std::optional<bool> did_cancel, std::optional<long long> waiting_ms,
                                              std::optional<int> paired_account_id)
    : kind_(kind),
      room_code_(std::move(room_code)),
      color_(color),
      instance_id_(std::move(instance_id)),
      host_(std::move(host)),
      port_(port),
      did_cancel_(did_cancel),
      waiting_ms_(waiting_ms),
      paired_account_id_(paired_account_id) {
}

MatchmakingQueryReply MatchmakingQueryReply::matched(const std::string& room_code, Color color,
                                                      const std::string& instance_id, const std::string& host,
                                                      uint16_t port, std::optional<int> paired_account_id) {
    return MatchmakingQueryReply(Kind::matched, room_code, color, instance_id, host, port, std::nullopt, std::nullopt,
                                  paired_account_id);
}

MatchmakingQueryReply MatchmakingQueryReply::waiting() {
    return MatchmakingQueryReply(Kind::waiting, std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                                  std::nullopt, std::nullopt, std::nullopt);
}

MatchmakingQueryReply MatchmakingQueryReply::not_found() {
    return MatchmakingQueryReply(Kind::not_found, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                                  std::nullopt, std::nullopt, std::nullopt, std::nullopt);
}

MatchmakingQueryReply MatchmakingQueryReply::cancelled(bool did_cancel) {
    return MatchmakingQueryReply(Kind::cancelled, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                                  std::nullopt, did_cancel, std::nullopt, std::nullopt);
}

MatchmakingQueryReply MatchmakingQueryReply::capacity_exhausted(const std::string& room_code, Color color,
                                                                  std::optional<int> paired_account_id) {
    return MatchmakingQueryReply(Kind::capacity_exhausted, room_code, color, std::nullopt, std::nullopt, std::nullopt,
                                  std::nullopt, std::nullopt, paired_account_id);
}

MatchmakingQueryReply MatchmakingQueryReply::elapsed(std::optional<long long> waiting_ms) {
    return MatchmakingQueryReply(Kind::elapsed, std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                                  std::nullopt, waiting_ms, std::nullopt);
}

std::string MatchmakingQueryReply::to_line() const {
    switch (kind_) {
        case Kind::matched: {
            std::string line = protocol_tokens::kMatchmakingMatched + " " + *room_code_ + " " +
                                color_to_token(*color_) + " " + *instance_id_ + " " + *host_ + " " +
                                std::to_string(*port_);
            if (paired_account_id_.has_value()) {
                line += " " + std::to_string(*paired_account_id_);
            }
            return line;
        }
        case Kind::waiting:
            return protocol_tokens::kMatchmakingWaiting;
        case Kind::not_found:
            return protocol_tokens::kMatchmakingNotFound;
        case Kind::cancelled:
            return protocol_tokens::kMatchmakingCancelled + " " + (*did_cancel_ ? "1" : "0");
        case Kind::elapsed:
            if (waiting_ms_.has_value()) {
                return protocol_tokens::kMatchmakingElapsed + " " + std::to_string(*waiting_ms_);
            }
            return protocol_tokens::kMatchmakingElapsed;
        case Kind::capacity_exhausted: {
            std::string line =
                protocol_tokens::kMatchmakingCapacityExhausted + " " + *room_code_ + " " + color_to_token(*color_);
            if (paired_account_id_.has_value()) {
                line += " " + std::to_string(*paired_account_id_);
            }
            return line;
        }
    }
    return protocol_tokens::kMatchmakingNotFound;
}

std::optional<MatchmakingQueryReply> MatchmakingQueryReply::from_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return std::nullopt;
    }

    if (tokens[0] == protocol_tokens::kMatchmakingMatched && (tokens.size() == 6 || tokens.size() == 7)) {
        std::optional<Color> color = color_from_token(tokens[2]);
        std::optional<uint16_t> port = port_from_token(tokens[5]);
        if (!color.has_value() || !port.has_value()) {
            return std::nullopt;
        }
        std::optional<int> paired_account_id;
        if (tokens.size() == 7) {
            try {
                paired_account_id = std::stoi(tokens[6]);
            } catch (const std::exception&) {
                return std::nullopt;
            }
        }
        return MatchmakingQueryReply::matched(tokens[1], *color, tokens[3], tokens[4], *port, paired_account_id);
    }

    if (tokens[0] == protocol_tokens::kMatchmakingWaiting && tokens.size() == 1) {
        return MatchmakingQueryReply::waiting();
    }

    if (tokens[0] == protocol_tokens::kMatchmakingNotFound && tokens.size() == 1) {
        return MatchmakingQueryReply::not_found();
    }

    if (tokens[0] == protocol_tokens::kMatchmakingCancelled && tokens.size() == 2) {
        if (tokens[1] == "1") {
            return MatchmakingQueryReply::cancelled(true);
        }
        if (tokens[1] == "0") {
            return MatchmakingQueryReply::cancelled(false);
        }
        return std::nullopt;
    }

    if (tokens[0] == protocol_tokens::kMatchmakingCapacityExhausted && (tokens.size() == 3 || tokens.size() == 4)) {
        std::optional<Color> color = color_from_token(tokens[2]);
        if (!color.has_value()) {
            return std::nullopt;
        }
        std::optional<int> paired_account_id;
        if (tokens.size() == 4) {
            try {
                paired_account_id = std::stoi(tokens[3]);
            } catch (const std::exception&) {
                return std::nullopt;
            }
        }
        return MatchmakingQueryReply::capacity_exhausted(tokens[1], *color, paired_account_id);
    }

    if (tokens[0] == protocol_tokens::kMatchmakingElapsed) {
        if (tokens.size() == 1) {
            return MatchmakingQueryReply::elapsed(std::nullopt);
        }
        if (tokens.size() == 2) {
            try {
                return MatchmakingQueryReply::elapsed(std::stoll(tokens[1]));
            } catch (const std::exception&) {
                return std::nullopt;
            }
        }
        return std::nullopt;
    }

    return std::nullopt;
}

bool MatchmakingQueryReply::operator==(const MatchmakingQueryReply& other) const {
    return kind_ == other.kind_ && room_code_ == other.room_code_ && color_ == other.color_ &&
           instance_id_ == other.instance_id_ && host_ == other.host_ && port_ == other.port_ &&
           did_cancel_ == other.did_cancel_ && waiting_ms_ == other.waiting_ms_ &&
           paired_account_id_ == other.paired_account_id_;
}
