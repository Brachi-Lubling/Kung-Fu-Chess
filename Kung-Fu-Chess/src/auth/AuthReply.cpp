#include "auth/AuthReply.h"

#include "protocol/ProtocolTokens.h"
#include "protocol/TokenUtils.h"

namespace {

const std::string& token_from_reason(AuthReply::Reason reason) {
    switch (reason) {
        case AuthReply::Reason::bad_credentials:
            return protocol_tokens::kBadCredentials;
        case AuthReply::Reason::username_taken:
            return protocol_tokens::kUsernameTaken;
        case AuthReply::Reason::already_logged_in:
            return protocol_tokens::kAlreadyLoggedIn;
        case AuthReply::Reason::unknown:
            break;
    }
    return protocol_tokens::kUnknown;
}

AuthReply::Reason reason_from_token(const std::string& token) {
    if (token == protocol_tokens::kBadCredentials) {
        return AuthReply::Reason::bad_credentials;
    }
    if (token == protocol_tokens::kUsernameTaken) {
        return AuthReply::Reason::username_taken;
    }
    if (token == protocol_tokens::kAlreadyLoggedIn) {
        return AuthReply::Reason::already_logged_in;
    }
    return AuthReply::Reason::unknown;
}

}

AuthReply::AuthReply(Kind kind, std::optional<int> account_id, std::optional<int> rating, std::optional<Reason> reason)
    : kind_(kind), account_id_(account_id), rating_(rating), reason_(reason) {
}

AuthReply AuthReply::ok(int account_id, int rating) {
    return AuthReply(Kind::ok, account_id, rating, std::nullopt);
}

AuthReply AuthReply::fail(Reason reason) {
    return AuthReply(Kind::fail, std::nullopt, std::nullopt, reason);
}

std::string AuthReply::to_line() const {
    switch (kind_) {
        case Kind::ok:
            return protocol_tokens::kAuthOk + " " + std::to_string(*account_id_) + " " + std::to_string(*rating_);
        case Kind::fail:
            break;
    }
    return protocol_tokens::kAuthFail + " " + token_from_reason(*reason_);
}

std::optional<AuthReply> AuthReply::from_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return std::nullopt;
    }

    if (tokens[0] == protocol_tokens::kAuthOk && tokens.size() == 3) {
        try {
            int account_id = std::stoi(tokens[1]);
            int rating = std::stoi(tokens[2]);
            return AuthReply::ok(account_id, rating);
        } catch (const std::exception&) {
            return std::nullopt;
        }
    }

    if (tokens[0] == protocol_tokens::kAuthFail && tokens.size() == 2) {
        return AuthReply::fail(reason_from_token(tokens[1]));
    }

    return std::nullopt;
}

bool AuthReply::operator==(const AuthReply& other) const {
    return kind_ == other.kind_ && account_id_ == other.account_id_ && rating_ == other.rating_ &&
           reason_ == other.reason_;
}
