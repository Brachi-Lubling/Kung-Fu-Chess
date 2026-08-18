#include "ThirdParty/doctest.h"

#include "auth/SqliteAccountStore.h"

#include <atomic>
#include <filesystem>

#include "Constants.h"

namespace {

std::filesystem::path unique_temp_db_path() {
    static std::atomic<int> counter{ 0 };
    return std::filesystem::temp_directory_path() /
           ("kfc_account_store_test_" + std::to_string(counter++) + ".sqlite3");
}

}

TEST_SUITE("SqliteAccountStore") {

TEST_CASE("creating an account with a fresh username succeeds") {
    SqliteAccountStore store(":memory:");
    CHECK(store.create_account("brachi", "pw1").has_value());
}

TEST_CASE("creating an account with an already-used username fails, original untouched") {
    SqliteAccountStore store(":memory:");
    REQUIRE(store.create_account("brachi", "pw1").has_value());

    CHECK_FALSE(store.create_account("brachi", "pw2").has_value());
    CHECK(store.authenticate("brachi", "pw1").has_value());
}

TEST_CASE("correct username and password authenticates as the created account") {
    SqliteAccountStore store(":memory:");
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    CHECK(store.authenticate("brachi", "secret") == created_id);
}

TEST_CASE("correct username with wrong password fails to authenticate") {
    SqliteAccountStore store(":memory:");
    REQUIRE(store.create_account("brachi", "secret").has_value());

    CHECK_FALSE(store.authenticate("brachi", "wrong").has_value());
}

TEST_CASE("a username that was never created fails to authenticate") {
    SqliteAccountStore store(":memory:");
    CHECK_FALSE(store.authenticate("ghost", "anything").has_value());
}

TEST_CASE("a freshly created account starts at the standard starting rating") {
    SqliteAccountStore store(":memory:");
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    CHECK(store.rating(*created_id) == constants::kStartingRating);
}

TEST_CASE("data survives across separate SqliteAccountStore instances on the same DB file") {
    const std::filesystem::path db_path = unique_temp_db_path();

    {
        SqliteAccountStore store(db_path.string());
        REQUIRE(store.create_account("brachi", "secret").has_value());
    }
    {
        SqliteAccountStore store(db_path.string());
        CHECK(store.authenticate("brachi", "secret").has_value());
    }

    std::filesystem::remove(db_path);
}

TEST_CASE("pointing at a brand-new, nonexistent DB file path bootstraps an empty schema instead of throwing") {
    const std::filesystem::path db_path = unique_temp_db_path();
    REQUIRE_FALSE(std::filesystem::exists(db_path));

    CHECK_NOTHROW(SqliteAccountStore(db_path.string()));

    {
        SqliteAccountStore store(db_path.string());
        CHECK_FALSE(store.authenticate("anyone", "x").has_value());
    }

    std::filesystem::remove(db_path);
}

TEST_CASE("a positive rating delta increases the rating by exactly that amount") {
    SqliteAccountStore store(":memory:");
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    store.apply_rating_delta(*created_id, 25);

    CHECK(store.rating(*created_id) == constants::kStartingRating + 25);
}

TEST_CASE("a negative rating delta decreases the rating by exactly that amount") {
    SqliteAccountStore store(":memory:");
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    store.apply_rating_delta(*created_id, -25);

    CHECK(store.rating(*created_id) == constants::kStartingRating - 25);
}

TEST_CASE("applying a rating delta returns the new rating, not the old one") {
    SqliteAccountStore store(":memory:");
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    const int new_rating = store.apply_rating_delta(*created_id, 25);

    CHECK(new_rating == constants::kStartingRating + 25);
}

TEST_CASE("applying a rating delta to an unknown account id throws out_of_range") {
    SqliteAccountStore store(":memory:");
    CHECK_THROWS_AS(store.apply_rating_delta(999, 25), std::out_of_range);
}

TEST_CASE("a zero rating delta leaves the rating unchanged") {
    SqliteAccountStore store(":memory:");
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    CHECK(store.apply_rating_delta(*created_id, 0) == constants::kStartingRating);
    CHECK(store.rating(*created_id) == constants::kStartingRating);
}

TEST_CASE("applying a rating delta to an unknown account id creates no row") {
    SqliteAccountStore store(":memory:");

    CHECK_THROWS_AS(store.apply_rating_delta(999, 25), std::out_of_range);

    CHECK_THROWS_AS(store.rating(999), std::out_of_range);
}

TEST_CASE("the rating returned by apply_rating_delta matches a later independent read") {
    SqliteAccountStore store(":memory:");
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    const int returned = store.apply_rating_delta(*created_id, 25);

    CHECK(store.rating(*created_id) == returned);
}

TEST_CASE("two sequential rating deltas on the same account accumulate") {
    SqliteAccountStore store(":memory:");
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    store.apply_rating_delta(*created_id, 25);
    const int new_rating = store.apply_rating_delta(*created_id, -10);

    CHECK(new_rating == constants::kStartingRating + 15);
}

}
