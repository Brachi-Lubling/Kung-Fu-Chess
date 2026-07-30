#include "auth/AccountQueryReply.h"

#include "protocol/ProtocolTokens.h"

AccountQueryReply::AccountQueryReply(Kind kind, std::optional<int> rating, std::optional<std::string> message)
    : kind_(kind), rating_(rating), message_(std::move(message)) {
}

AccountQueryReply AccountQueryReply::ok(int rating) {
    return AccountQueryReply(Kind::ok, rating, std::nullopt);
}

AccountQueryReply AccountQueryReply::not_found() {
    return AccountQueryReply(Kind::not_found, std::nullopt, std::nullopt);
}

AccountQueryReply AccountQueryReply::error(const std::string& message) {
    return AccountQueryReply(Kind::error, std::nullopt, message);
}

std::string AccountQueryReply::to_line() const {
    switch (kind_) {
        case Kind::ok:
            return protocol_tokens::kAccountQueryOk + " " + std::to_string(*rating_);
        case Kind::not_found:
            return protocol_tokens::kAccountQueryNotFound;
        case Kind::error:
            break;
    }
    return protocol_tokens::kAccountQueryError + " " + *message_;
}

std::optional<AccountQueryReply> AccountQueryReply::from_line(const std::string& line) {
    const size_t space = line.find(' ');
    const std::string kind_token = space == std::string::npos ? line : line.substr(0, space);
    const std::string rest = space == std::string::npos ? std::string() : line.substr(space + 1);

    if (kind_token == protocol_tokens::kAccountQueryNotFound && space == std::string::npos) {
        return AccountQueryReply::not_found();
    }

    if (kind_token == protocol_tokens::kAccountQueryOk && space != std::string::npos) {
        try {
            return AccountQueryReply::ok(std::stoi(rest));
        } catch (const std::exception&) {
            return std::nullopt;
        }
    }

    if (kind_token == protocol_tokens::kAccountQueryError && space != std::string::npos) {
        return AccountQueryReply::error(rest);
    }

    return std::nullopt;
}

bool AccountQueryReply::operator==(const AccountQueryReply& other) const {
    return kind_ == other.kind_ && rating_ == other.rating_ && message_ == other.message_;
}
