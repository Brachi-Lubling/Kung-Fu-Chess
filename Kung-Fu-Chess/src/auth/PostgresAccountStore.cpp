#include "auth/PostgresAccountStore.h"

#include <stdexcept>

#include <libpq-fe.h>

#include "Constants.h"
#include "auth/PasswordHasher.h"

namespace {

// PostgreSQL's SQLSTATE for a unique-constraint violation (23505).
bool is_unique_violation(PGresult* result) {
    const char* sqlstate = PQresultErrorField(result, PG_DIAG_SQLSTATE);
    return sqlstate != nullptr && std::string(sqlstate) == "23505";
}

}

PostgresAccountStore::PostgresAccountStore(const std::string& conninfo) : conn_(nullptr) {
    conn_ = PQconnectdb(conninfo.c_str());
    if (PQstatus(conn_) != CONNECTION_OK) {
        const std::string message = PQerrorMessage(conn_);
        PQfinish(conn_);
        throw std::runtime_error("Failed to connect to account database: " + message);
    }

    const std::string create_table_sql =
        "CREATE TABLE IF NOT EXISTS accounts ("
        "id SERIAL PRIMARY KEY, "
        "username TEXT UNIQUE NOT NULL, "
        "salt TEXT NOT NULL, "
        "password_hash TEXT NOT NULL, "
        "rating INTEGER NOT NULL DEFAULT " +
        std::to_string(constants::kStartingRating) + ")";

    PGresult* result = PQexec(conn_, create_table_sql.c_str());
    if (PQresultStatus(result) != PGRES_COMMAND_OK) {
        const std::string message = PQerrorMessage(conn_);
        PQclear(result);
        PQfinish(conn_);
        throw std::runtime_error("Failed to create accounts schema: " + message);
    }
    PQclear(result);
}

PostgresAccountStore::~PostgresAccountStore() {
    PQfinish(conn_);
}

std::optional<int> PostgresAccountStore::create_account(const std::string& username, const std::string& password) {
    const std::string salt = PasswordHasher::generate_salt();
    const std::string password_hash = PasswordHasher::hash(password, salt);

    std::lock_guard<std::mutex> lock(mutex_);

    const char* sql = "INSERT INTO accounts (username, salt, password_hash) VALUES ($1, $2, $3) RETURNING id";
    const char* params[] = {username.c_str(), salt.c_str(), password_hash.c_str()};

    PGresult* result = PQexecParams(conn_, sql, 3, nullptr, params, nullptr, nullptr, 0);
    const ExecStatusType status = PQresultStatus(result);

    if (status != PGRES_TUPLES_OK) {
        const bool duplicate = is_unique_violation(result);
        const std::string message = PQerrorMessage(conn_);
        PQclear(result);
        if (duplicate) {
            return std::nullopt;
        }
        throw std::runtime_error("Failed to insert account: " + message);
    }

    const int account_id = std::stoi(PQgetvalue(result, 0, 0));
    PQclear(result);
    return account_id;
}

std::optional<int> PostgresAccountStore::authenticate(const std::string& username, const std::string& password) {
    std::lock_guard<std::mutex> lock(mutex_);

    const char* sql = "SELECT id, salt, password_hash FROM accounts WHERE username = $1";
    const char* params[] = {username.c_str()};

    PGresult* result = PQexecParams(conn_, sql, 1, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(result) != PGRES_TUPLES_OK) {
        const std::string message = PQerrorMessage(conn_);
        PQclear(result);
        throw std::runtime_error("Failed to authenticate account: " + message);
    }

    std::optional<int> account_id;
    if (PQntuples(result) > 0) {
        const int id = std::stoi(PQgetvalue(result, 0, 0));
        const std::string salt = PQgetvalue(result, 0, 1);
        const std::string stored_hash = PQgetvalue(result, 0, 2);

        if (PasswordHasher::verify(password, salt, stored_hash)) {
            account_id = id;
        }
    }

    PQclear(result);
    return account_id;
}

int PostgresAccountStore::rating(int account_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return rating_locked(account_id);
}

int PostgresAccountStore::apply_rating_delta(int account_id, int delta) {
    std::lock_guard<std::mutex> lock(mutex_);

    const std::string delta_str = std::to_string(delta);
    const std::string id_str = std::to_string(account_id);
    const char* sql = "UPDATE accounts SET rating = rating + $1 WHERE id = $2 RETURNING rating";
    const char* params[] = {delta_str.c_str(), id_str.c_str()};

    PGresult* result = PQexecParams(conn_, sql, 2, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(result) != PGRES_TUPLES_OK) {
        const std::string message = PQerrorMessage(conn_);
        PQclear(result);
        throw std::runtime_error("Failed to update rating: " + message);
    }

    if (PQntuples(result) == 0) {
        PQclear(result);
        throw std::out_of_range("No account with id " + std::to_string(account_id));
    }

    const int updated_rating = std::stoi(PQgetvalue(result, 0, 0));
    PQclear(result);
    return updated_rating;
}

int PostgresAccountStore::rating_locked(int account_id) const {
    const std::string id_str = std::to_string(account_id);
    const char* sql = "SELECT rating FROM accounts WHERE id = $1";
    const char* params[] = {id_str.c_str()};

    PGresult* result = PQexecParams(conn_, sql, 1, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(result) != PGRES_TUPLES_OK) {
        const std::string message = PQerrorMessage(conn_);
        PQclear(result);
        throw std::runtime_error("Failed to read rating: " + message);
    }

    if (PQntuples(result) == 0) {
        PQclear(result);
        throw std::out_of_range("No account with id " + std::to_string(account_id));
    }

    const int value = std::stoi(PQgetvalue(result, 0, 0));
    PQclear(result);
    return value;
}
