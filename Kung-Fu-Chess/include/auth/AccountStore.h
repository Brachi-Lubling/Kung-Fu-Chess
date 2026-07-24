#pragma once

#include <mutex>
#include <optional>
#include <string>

struct sqlite3;

// Owns one SQLite connection (the "accounts" table: id, username, salt, password_hash,
// rating) behind its own mutex, same "owns a resource behind its own lock" shape as
// GameRoom owning a Controller. Every query goes through a prepared statement -- no
// string-concatenated SQL -- so untrusted usernames/passwords can never reach the SQL
// parser as anything but bound parameters.
class AccountStore {
public:
    // Opens (or creates, if absent) the SQLite database at db_path and ensures its
    // schema exists.
    explicit AccountStore(const std::string& db_path);
    ~AccountStore();

    AccountStore(const AccountStore&) = delete;
    AccountStore& operator=(const AccountStore&) = delete;

    // nullopt if the username is already taken.
    std::optional<int> create_account(const std::string& username, const std::string& password);

    // nullopt if no such username, or the password is wrong.
    std::optional<int> authenticate(const std::string& username, const std::string& password);

    // Starting rating for a fresh account is constants::kStartingRating. Throws
    // std::out_of_range if account_id doesn't exist.
    int rating(int account_id) const;

private:
    sqlite3* db_;
    mutable std::mutex mutex_;
};
