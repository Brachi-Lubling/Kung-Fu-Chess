#include "auth/SqliteAccountStore.h"

#include <stdexcept>

#include "sqlite3.h"

#include "Constants.h"
#include "auth/PasswordHasher.h"

namespace {

int last_insert_id(sqlite3* db) {
    return static_cast<int>(sqlite3_last_insert_rowid(db));
}

}

SqliteAccountStore::SqliteAccountStore(const std::string& db_path) : db_(nullptr) {
    if (sqlite3_open(db_path.c_str(), &db_) != SQLITE_OK) {
        const std::string message = sqlite3_errmsg(db_);
        sqlite3_close(db_);
        throw std::runtime_error("Failed to open account database: " + message);
    }

    const std::string create_table_sql =
        "CREATE TABLE IF NOT EXISTS accounts ("
        "id INTEGER PRIMARY KEY, "
        "username TEXT UNIQUE NOT NULL, "
        "salt TEXT NOT NULL, "
        "password_hash TEXT NOT NULL, "
        "rating INTEGER NOT NULL DEFAULT " +
        std::to_string(constants::kStartingRating) + ")";

    char* error_message = nullptr;
    if (sqlite3_exec(db_, create_table_sql.c_str(), nullptr, nullptr, &error_message) != SQLITE_OK) {
        const std::string message = error_message ? error_message : "unknown error";
        sqlite3_free(error_message);
        sqlite3_close(db_);
        throw std::runtime_error("Failed to create accounts schema: " + message);
    }
}

SqliteAccountStore::~SqliteAccountStore() {
    sqlite3_close(db_);
}

std::optional<int> SqliteAccountStore::create_account(const std::string& username, const std::string& password) {
    const std::string salt = PasswordHasher::generate_salt();
    const std::string password_hash = PasswordHasher::hash(password, salt);

    std::lock_guard<std::mutex> lock(mutex_);

    sqlite3_stmt* statement = nullptr;
    const char* sql = "INSERT INTO accounts (username, salt, password_hash) VALUES (?, ?, ?)";
    if (sqlite3_prepare_v2(db_, sql, -1, &statement, nullptr) != SQLITE_OK) {
        throw std::runtime_error("Failed to prepare insert statement: " + std::string(sqlite3_errmsg(db_)));
    }

    sqlite3_bind_text(statement, 1, username.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(statement, 2, salt.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(statement, 3, password_hash.c_str(), -1, SQLITE_TRANSIENT);

    const int step_result = sqlite3_step(statement);
    sqlite3_finalize(statement);

    if (step_result == SQLITE_CONSTRAINT) {
        return std::nullopt;
    }
    if (step_result != SQLITE_DONE) {
        throw std::runtime_error("Failed to insert account: " + std::string(sqlite3_errmsg(db_)));
    }

    return last_insert_id(db_);
}

std::optional<int> SqliteAccountStore::authenticate(const std::string& username, const std::string& password) {
    std::lock_guard<std::mutex> lock(mutex_);

    sqlite3_stmt* statement = nullptr;
    const char* sql = "SELECT id, salt, password_hash FROM accounts WHERE username = ?";
    if (sqlite3_prepare_v2(db_, sql, -1, &statement, nullptr) != SQLITE_OK) {
        throw std::runtime_error("Failed to prepare select statement: " + std::string(sqlite3_errmsg(db_)));
    }

    sqlite3_bind_text(statement, 1, username.c_str(), -1, SQLITE_TRANSIENT);

    std::optional<int> account_id;
    if (sqlite3_step(statement) == SQLITE_ROW) {
        const int id = sqlite3_column_int(statement, 0);
        const std::string salt = reinterpret_cast<const char*>(sqlite3_column_text(statement, 1));
        const std::string stored_hash = reinterpret_cast<const char*>(sqlite3_column_text(statement, 2));

        if (PasswordHasher::verify(password, salt, stored_hash)) {
            account_id = id;
        }
    }

    sqlite3_finalize(statement);
    return account_id;
}

int SqliteAccountStore::rating(int account_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return rating_locked(account_id);
}

int SqliteAccountStore::apply_rating_delta(int account_id, int delta) {
    std::lock_guard<std::mutex> lock(mutex_);

    sqlite3_stmt* statement = nullptr;
    const char* sql = "UPDATE accounts SET rating = rating + ? WHERE id = ? RETURNING rating";
    if (sqlite3_prepare_v2(db_, sql, -1, &statement, nullptr) != SQLITE_OK) {
        throw std::runtime_error("Failed to prepare rating update statement: " + std::string(sqlite3_errmsg(db_)));
    }

    sqlite3_bind_int(statement, 1, delta);
    sqlite3_bind_int(statement, 2, account_id);

    const int step_result = sqlite3_step(statement);
    std::optional<int> updated_rating;
    if (step_result == SQLITE_ROW) {
        updated_rating = sqlite3_column_int(statement, 0);
    }

    sqlite3_finalize(statement);

    if (step_result != SQLITE_ROW && step_result != SQLITE_DONE) {
        throw std::runtime_error("Failed to update rating: " + std::string(sqlite3_errmsg(db_)));
    }
    if (!updated_rating.has_value()) {
        throw std::out_of_range("No account with id " + std::to_string(account_id));
    }

    return *updated_rating;
}

int SqliteAccountStore::rating_locked(int account_id) const {
    sqlite3_stmt* statement = nullptr;
    const char* sql = "SELECT rating FROM accounts WHERE id = ?";
    if (sqlite3_prepare_v2(db_, sql, -1, &statement, nullptr) != SQLITE_OK) {
        throw std::runtime_error("Failed to prepare rating statement: " + std::string(sqlite3_errmsg(db_)));
    }

    sqlite3_bind_int(statement, 1, account_id);

    std::optional<int> result;
    if (sqlite3_step(statement) == SQLITE_ROW) {
        result = sqlite3_column_int(statement, 0);
    }

    sqlite3_finalize(statement);

    if (!result.has_value()) {
        throw std::out_of_range("No account with id " + std::to_string(account_id));
    }

    return *result;
}
