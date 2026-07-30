#include "auth/AccountQuery.h"

#include "protocol/ProtocolTokens.h"
#include "protocol/TokenUtils.h"

AccountQuery::AccountQuery(Kind kind, int account_id, std::optional<int> delta)
    : kind_(kind), account_id_(account_id), delta_(delta) {
}

AccountQuery AccountQuery::rating(int account_id) {
    return AccountQuery(Kind::rating, account_id, std::nullopt);
}

AccountQuery AccountQuery::apply_rating_delta(int account_id, int delta) {
    return AccountQuery(Kind::apply_rating_delta, account_id, delta);
}

std::string AccountQuery::to_line() const {
    switch (kind_) {
        case Kind::apply_rating_delta:
            return protocol_tokens::kAccountApplyRatingDelta + " " + std::to_string(account_id_) + " " +
                   std::to_string(*delta_);
        case Kind::rating:
            break;
    }
    return protocol_tokens::kAccountRating + " " + std::to_string(account_id_);
}

std::optional<AccountQuery> AccountQuery::from_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return std::nullopt;
    }

    if (tokens[0] == protocol_tokens::kAccountRating && tokens.size() == 2) {
        try {
            return AccountQuery::rating(std::stoi(tokens[1]));
        } catch (const std::exception&) {
            return std::nullopt;
        }
    }

    if (tokens[0] == protocol_tokens::kAccountApplyRatingDelta && tokens.size() == 3) {
        try {
            return AccountQuery::apply_rating_delta(std::stoi(tokens[1]), std::stoi(tokens[2]));
        } catch (const std::exception&) {
            return std::nullopt;
        }
    }

    return std::nullopt;
}

bool AccountQuery::operator==(const AccountQuery& other) const {
    return kind_ == other.kind_ && account_id_ == other.account_id_ && delta_ == other.delta_;
}
