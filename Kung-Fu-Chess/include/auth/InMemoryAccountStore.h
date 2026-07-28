#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include "auth/AccountStore.h"

class InMemoryAccountStore : public AccountStore {
public:
    std::optional<int> create_account(const std::string& username, const std::string& password) override;

    std::optional<int> authenticate(const std::string& username, const std::string& password) override;

    int rating(int account_id) const override;

    int apply_rating_delta(int account_id, int delta) override;

private:
    struct Account {
        std::string username;
        std::string salt;
        std::string password_hash;
        int rating;
    };

    const Account& account_locked(int account_id) const;

    std::unordered_map<int, Account> accounts_;
    mutable std::mutex mutex_;
    int next_account_id_ = 1;
};
