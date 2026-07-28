#pragma once

#include <mutex>
#include <optional>
#include <string>

struct sqlite3;

class AccountStore {
public:
    explicit AccountStore(const std::string& db_path);
    ~AccountStore();

    AccountStore(const AccountStore&) = delete;
    AccountStore& operator=(const AccountStore&) = delete;

    std::optional<int> create_account(const std::string& username, const std::string& password);

    std::optional<int> authenticate(const std::string& username, const std::string& password);

    int rating(int account_id) const;

    int apply_rating_delta(int account_id, int delta);

private:
    int rating_locked(int account_id) const;

    sqlite3* db_;
    mutable std::mutex mutex_;
};
