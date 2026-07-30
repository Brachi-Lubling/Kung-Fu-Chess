#include "matchmaker/MatchmakingQuery.h"

#include "protocol/ProtocolTokens.h"
#include "protocol/TokenUtils.h"

MatchmakingQuery::MatchmakingQuery(Kind kind, int account_id, std::optional<int> rating)
    : kind_(kind), account_id_(account_id), rating_(rating) {
}

MatchmakingQuery MatchmakingQuery::enqueue(int account_id, int rating) {
    return MatchmakingQuery(Kind::enqueue, account_id, rating);
}

MatchmakingQuery MatchmakingQuery::poll(int account_id) {
    return MatchmakingQuery(Kind::poll, account_id, std::nullopt);
}

MatchmakingQuery MatchmakingQuery::cancel(int account_id) {
    return MatchmakingQuery(Kind::cancel, account_id, std::nullopt);
}

MatchmakingQuery MatchmakingQuery::waiting_ms(int account_id) {
    return MatchmakingQuery(Kind::waiting_ms, account_id, std::nullopt);
}

std::string MatchmakingQuery::to_line() const {
    switch (kind_) {
        case Kind::enqueue:
            return protocol_tokens::kMatchmakingEnqueue + " " + std::to_string(account_id_) + " " +
                   std::to_string(*rating_);
        case Kind::poll:
            return protocol_tokens::kMatchmakingPoll + " " + std::to_string(account_id_);
        case Kind::cancel:
            return protocol_tokens::kMatchmakingCancel + " " + std::to_string(account_id_);
        case Kind::waiting_ms:
            break;
    }
    return protocol_tokens::kMatchmakingWaitingMs + " " + std::to_string(account_id_);
}

std::optional<MatchmakingQuery> MatchmakingQuery::from_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return std::nullopt;
    }

    if (tokens[0] == protocol_tokens::kMatchmakingEnqueue && tokens.size() == 3) {
        try {
            return MatchmakingQuery::enqueue(std::stoi(tokens[1]), std::stoi(tokens[2]));
        } catch (const std::exception&) {
            return std::nullopt;
        }
    }

    if (tokens[0] == protocol_tokens::kMatchmakingPoll && tokens.size() == 2) {
        try {
            return MatchmakingQuery::poll(std::stoi(tokens[1]));
        } catch (const std::exception&) {
            return std::nullopt;
        }
    }

    if (tokens[0] == protocol_tokens::kMatchmakingCancel && tokens.size() == 2) {
        try {
            return MatchmakingQuery::cancel(std::stoi(tokens[1]));
        } catch (const std::exception&) {
            return std::nullopt;
        }
    }

    if (tokens[0] == protocol_tokens::kMatchmakingWaitingMs && tokens.size() == 2) {
        try {
            return MatchmakingQuery::waiting_ms(std::stoi(tokens[1]));
        } catch (const std::exception&) {
            return std::nullopt;
        }
    }

    return std::nullopt;
}

bool MatchmakingQuery::operator==(const MatchmakingQuery& other) const {
    return kind_ == other.kind_ && account_id_ == other.account_id_ && rating_ == other.rating_;
}
