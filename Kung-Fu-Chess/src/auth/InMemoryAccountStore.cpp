#include "auth/InMemoryAccountStore.h"

#include <stdexcept>

#include "Constants.h"
#include "auth/PasswordHasher.h"

std::optional<int> InMemoryAccountStore::create_account(const std::string& username, const std::string& password) {
    const std::string salt = PasswordHasher::generate_salt();
    const std::string password_hash = PasswordHasher::hash(password, salt);

    std::lock_guard<std::mutex> lock(mutex_);

    for (const auto& entry : accounts_) {
        if (entry.second.username == username) {
            return std::nullopt;
        }
    }

    const int account_id = next_account_id_++;
    accounts_.emplace(account_id, Account{ username, salt, password_hash, constants::kStartingRating });
    return account_id;
}

std::optional<int> InMemoryAccountStore::authenticate(const std::string& username, const std::string& password) {
    std::lock_guard<std::mutex> lock(mutex_);

    for (const auto& entry : accounts_) {
        if (entry.second.username == username &&
            PasswordHasher::verify(password, entry.second.salt, entry.second.password_hash)) {
            return entry.first;
        }
    }
    return std::nullopt;
}

int InMemoryAccountStore::rating(int account_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return account_locked(account_id).rating;
}

int InMemoryAccountStore::apply_rating_delta(int account_id, int delta) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = accounts_.find(account_id);
    if (it == accounts_.end()) {
        throw std::out_of_range("No account with id " + std::to_string(account_id));
    }
    it->second.rating += delta;
    return it->second.rating;
}

const InMemoryAccountStore::Account& InMemoryAccountStore::account_locked(int account_id) const {
    auto it = accounts_.find(account_id);
    if (it == accounts_.end()) {
        throw std::out_of_range("No account with id " + std::to_string(account_id));
    }
    return it->second;
}
