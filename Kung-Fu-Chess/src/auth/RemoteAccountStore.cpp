#include "auth/RemoteAccountStore.h"

#include <stdexcept>

#include "Constants.h"
#include "auth/AccountQuery.h"
#include "auth/AuthCommand.h"

RemoteAccountStore::RemoteAccountStore(const std::string& host, int port, std::string client_id)
    : client_(host, port, std::move(client_id)) {
}

AuthReply RemoteAccountStore::send_auth(const std::string& line) const {
    std::optional<std::string> reply_line =
        client_.request(constants::kAuthRequestQueue, line, constants::kAuthRequestTimeoutSeconds);
    if (!reply_line) {
        throw std::runtime_error("Auth service did not respond in time");
    }

    std::optional<AuthReply> reply = AuthReply::from_line(*reply_line);
    if (!reply) {
        throw std::runtime_error("Auth service returned an unparseable reply: " + *reply_line);
    }
    return *reply;
}

AccountQueryReply RemoteAccountStore::send_query(const std::string& line) const {
    std::optional<std::string> reply_line =
        client_.request(constants::kAuthRequestQueue, line, constants::kAuthRequestTimeoutSeconds);
    if (!reply_line) {
        throw std::runtime_error("Auth service did not respond in time");
    }

    std::optional<AccountQueryReply> reply = AccountQueryReply::from_line(*reply_line);
    if (!reply) {
        throw std::runtime_error("Auth service returned an unparseable reply: " + *reply_line);
    }
    return *reply;
}

std::optional<int> RemoteAccountStore::create_account(const std::string& username, const std::string& password) {
    const AuthReply reply = send_auth(AuthCommand::register_account(username, password).to_line());
    if (reply.kind() == AuthReply::Kind::fail) {
        return std::nullopt;
    }
    return reply.account_id();
}

std::optional<int> RemoteAccountStore::authenticate(const std::string& username, const std::string& password) {
    const AuthReply reply = send_auth(AuthCommand::login(username, password).to_line());
    if (reply.kind() == AuthReply::Kind::fail) {
        return std::nullopt;
    }
    return reply.account_id();
}

int RemoteAccountStore::rating(int account_id) const {
    const AccountQueryReply reply = send_query(AccountQuery::rating(account_id).to_line());
    switch (reply.kind()) {
        case AccountQueryReply::Kind::ok:
            return *reply.rating();
        case AccountQueryReply::Kind::not_found:
            throw std::out_of_range("No account with id " + std::to_string(account_id));
        case AccountQueryReply::Kind::error:
            break;
    }
    throw std::runtime_error("Auth service error: " + reply.message().value_or("unknown"));
}

int RemoteAccountStore::apply_rating_delta(int account_id, int delta) {
    const AccountQueryReply reply = send_query(AccountQuery::apply_rating_delta(account_id, delta).to_line());
    switch (reply.kind()) {
        case AccountQueryReply::Kind::ok:
            return *reply.rating();
        case AccountQueryReply::Kind::not_found:
            throw std::out_of_range("No account with id " + std::to_string(account_id));
        case AccountQueryReply::Kind::error:
            break;
    }
    throw std::runtime_error("Auth service error: " + reply.message().value_or("unknown"));
}
