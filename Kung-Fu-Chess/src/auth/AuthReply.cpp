#include "auth/AuthReply.h"

#include "protocol/TokenUtils.h"

AuthReply::AuthReply(Kind kind, std::optional<int> account_id, std::optional<int> rating, std::optional<std::string> reason)
    : kind_(kind), account_id_(account_id), rating_(rating), reason_(std::move(reason)) {
}

AuthReply AuthReply::ok(int account_id, int rating) {
    return AuthReply(Kind::ok, account_id, rating, std::nullopt);
}

AuthReply AuthReply::fail(const std::string& reason) {
    return AuthReply(Kind::fail, std::nullopt, std::nullopt, reason);
}

std::string AuthReply::to_line() const {
    switch (kind_) {
        case Kind::ok:
            return "auth_ok " + std::to_string(*account_id_) + " " + std::to_string(*rating_);
        case Kind::fail:
            return "auth_fail " + *reason_;
    }
    return "auth_fail " + *reason_; // unreachable; silences a missing-return warning
}

std::optional<AuthReply> AuthReply::from_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return std::nullopt;
    }

    if (tokens[0] == "auth_ok" && tokens.size() == 3) {
        try {
            int account_id = std::stoi(tokens[1]);
            int rating = std::stoi(tokens[2]);
            return AuthReply::ok(account_id, rating);
        } catch (const std::exception&) {
            return std::nullopt; // non-numeric account_id/rating
        }
    }

    if (tokens[0] == "auth_fail" && tokens.size() == 2) {
        return AuthReply::fail(tokens[1]);
    }

    return std::nullopt;
}

bool AuthReply::operator==(const AuthReply& other) const {
    return kind_ == other.kind_ && account_id_ == other.account_id_ && rating_ == other.rating_ &&
           reason_ == other.reason_;
}
