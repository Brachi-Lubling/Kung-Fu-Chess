#include "ThirdParty/doctest.h"

#include "auth/PostgresAccountStore.h"

#include <libpq-fe.h>

#include <memory>
#include <string>

#include "Constants.h"

namespace {

// Opt-in only: runs against a real Postgres when POSTGRES_TEST_URL is set
// (e.g. "postgresql://postgres:kfcdev@localhost:5432/kungfuchess" for the
// project's Docker container). Skipped entirely otherwise, so a normal dev
// build/CI run never needs a live database.
std::string test_conninfo() {
    char* url = nullptr;
    size_t len = 0;
    _dupenv_s(&url, &len, "POSTGRES_TEST_URL");
    const std::unique_ptr<char, decltype(&free)> owned(url, &free);
    return owned ? std::string(owned.get()) : std::string();
}

void reset_accounts_table(const std::string& conninfo) {
    PGconn* conn = PQconnectdb(conninfo.c_str());
    PGresult* result = PQexec(conn, "DROP TABLE IF EXISTS accounts");
    PQclear(result);
    PQfinish(conn);
}

const bool kSkipIfNoLivePostgres = test_conninfo().empty();

}

TEST_SUITE("PostgresAccountStore") {

TEST_CASE("creating an account with a fresh username succeeds" * doctest::skip(kSkipIfNoLivePostgres)) {
    const std::string conninfo = test_conninfo();
    reset_accounts_table(conninfo);
    PostgresAccountStore store(conninfo);

    CHECK(store.create_account("brachi", "pw1").has_value());
}

TEST_CASE("creating an account with an already-used username fails, original untouched" *
          doctest::skip(kSkipIfNoLivePostgres)) {
    const std::string conninfo = test_conninfo();
    reset_accounts_table(conninfo);
    PostgresAccountStore store(conninfo);
    REQUIRE(store.create_account("brachi", "pw1").has_value());

    CHECK_FALSE(store.create_account("brachi", "pw2").has_value());
    CHECK(store.authenticate("brachi", "pw1").has_value());
}

TEST_CASE("correct username and password authenticates as the created account" *
          doctest::skip(kSkipIfNoLivePostgres)) {
    const std::string conninfo = test_conninfo();
    reset_accounts_table(conninfo);
    PostgresAccountStore store(conninfo);
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    CHECK(store.authenticate("brachi", "secret") == created_id);
}

TEST_CASE("correct username with wrong password fails to authenticate" * doctest::skip(kSkipIfNoLivePostgres)) {
    const std::string conninfo = test_conninfo();
    reset_accounts_table(conninfo);
    PostgresAccountStore store(conninfo);
    REQUIRE(store.create_account("brachi", "secret").has_value());

    CHECK_FALSE(store.authenticate("brachi", "wrong").has_value());
}

TEST_CASE("a freshly created account starts at the standard starting rating" *
          doctest::skip(kSkipIfNoLivePostgres)) {
    const std::string conninfo = test_conninfo();
    reset_accounts_table(conninfo);
    PostgresAccountStore store(conninfo);
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    CHECK(store.rating(*created_id) == constants::kStartingRating);
}

TEST_CASE("applying a rating delta returns the new rating, not the old one" *
          doctest::skip(kSkipIfNoLivePostgres)) {
    const std::string conninfo = test_conninfo();
    reset_accounts_table(conninfo);
    PostgresAccountStore store(conninfo);
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    const int new_rating = store.apply_rating_delta(*created_id, 25);

    CHECK(new_rating == constants::kStartingRating + 25);
    CHECK(store.rating(*created_id) == new_rating);
}

TEST_CASE("applying a rating delta to an unknown account id throws out_of_range" *
          doctest::skip(kSkipIfNoLivePostgres)) {
    const std::string conninfo = test_conninfo();
    reset_accounts_table(conninfo);
    PostgresAccountStore store(conninfo);

    CHECK_THROWS_AS(store.apply_rating_delta(999, 25), std::out_of_range);
}

TEST_CASE("two sequential rating deltas on the same account accumulate" * doctest::skip(kSkipIfNoLivePostgres)) {
    const std::string conninfo = test_conninfo();
    reset_accounts_table(conninfo);
    PostgresAccountStore store(conninfo);
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    store.apply_rating_delta(*created_id, 25);
    const int new_rating = store.apply_rating_delta(*created_id, -10);

    CHECK(new_rating == constants::kStartingRating + 15);
}

}
