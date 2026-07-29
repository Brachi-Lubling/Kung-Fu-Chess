#pragma once

#include <mutex>
#include <optional>
#include <string>

#include "auth/AccountStore.h"

struct pg_conn;
typedef struct pg_conn PGconn;

class PostgresAccountStore : public AccountStore {
public:
    explicit PostgresAccountStore(const std::string& conninfo);
    ~PostgresAccountStore() override;

    std::optional<int> create_account(const std::string& username, const std::string& password) override;

    std::optional<int> authenticate(const std::string& username, const std::string& password) override;

    int rating(int account_id) const override;

    int apply_rating_delta(int account_id, int delta) override;

private:
    int rating_locked(int account_id) const;

    PGconn* conn_;
    mutable std::mutex mutex_;
};
