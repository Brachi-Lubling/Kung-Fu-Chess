#pragma once

#include <optional>
#include <string>

class AccountStore {
public:
    AccountStore() = default;
    virtual ~AccountStore() = default;

    AccountStore(const AccountStore&) = delete;
    AccountStore& operator=(const AccountStore&) = delete;

    virtual std::optional<int> create_account(const std::string& username, const std::string& password) = 0;

    virtual std::optional<int> authenticate(const std::string& username, const std::string& password) = 0;

    virtual int rating(int account_id) const = 0;

    virtual int apply_rating_delta(int account_id, int delta) = 0;
};
