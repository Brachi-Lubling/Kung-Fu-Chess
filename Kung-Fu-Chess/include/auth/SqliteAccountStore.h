#pragma once

#include <mutex>
#include <optional>
#include <string>

#include "auth/AccountStore.h"

struct sqlite3;

class SqliteAccountStore : public AccountStore {
public:
    explicit SqliteAccountStore(const std::string& db_path);
    ~SqliteAccountStore() override;

    std::optional<int> create_account(const std::string& username, const std::string& password) override;

    std::optional<int> authenticate(const std::string& username, const std::string& password) override;

    int rating(int account_id) const override;

    int apply_rating_delta(int account_id, int delta) override;

private:
    int rating_locked(int account_id) const;

    sqlite3* db_;
    mutable std::mutex mutex_;
};
