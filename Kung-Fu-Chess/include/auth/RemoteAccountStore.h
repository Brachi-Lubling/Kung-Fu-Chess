#pragma once

#include <optional>
#include <string>

#include "auth/AccountQueryReply.h"
#include "auth/AccountStore.h"
#include "auth/AuthReply.h"
#include "server/RedisRequestClient.h"

// An AccountStore that answers all four methods over the network instead of a local DB
// connection, via a kfc_auth service reachable through RedisRequestClient. Every other
// caller (GameServer, LobbyCoordinator, GameRatingUpdater, AuthCommandProcessor) already
// takes AccountStore& and needs zero changes -- this is the one new implementation of an
// existing seam, the same shape SqliteAccountStore -> PostgresAccountStore already proved.
class RemoteAccountStore : public AccountStore {
public:
    RemoteAccountStore(const std::string& host, int port, std::string client_id);
    ~RemoteAccountStore() override = default;

    std::optional<int> create_account(const std::string& username, const std::string& password) override;

    std::optional<int> authenticate(const std::string& username, const std::string& password) override;

    int rating(int account_id) const override;

    int apply_rating_delta(int account_id, int delta) override;

private:
    AuthReply send_auth(const std::string& line) const;
    AccountQueryReply send_query(const std::string& line) const;

    // RedisRequestClient::request() does real socket I/O and advances an internal request
    // counter -- mutable so rating() can stay const at the AccountStore interface level,
    // the same way SqliteAccountStore/PostgresAccountStore keep a mutable mutex_ for the
    // same reason.
    mutable RedisRequestClient client_;
};
