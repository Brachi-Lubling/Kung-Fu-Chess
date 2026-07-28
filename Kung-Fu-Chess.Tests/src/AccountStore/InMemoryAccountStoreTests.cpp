#include "ThirdParty/doctest.h"

#include "auth/InMemoryAccountStore.h"

#include <stdexcept>

#include "Constants.h"

TEST_SUITE("InMemoryAccountStore") {

TEST_CASE("creating an account with a fresh username succeeds") {
    InMemoryAccountStore store;
    CHECK(store.create_account("brachi", "pw1").has_value());
}

TEST_CASE("creating an account with an already-used username fails, original untouched") {
    InMemoryAccountStore store;
    REQUIRE(store.create_account("brachi", "pw1").has_value());

    CHECK_FALSE(store.create_account("brachi", "pw2").has_value());
    CHECK(store.authenticate("brachi", "pw1").has_value());
}

TEST_CASE("correct username and password authenticates as the created account") {
    InMemoryAccountStore store;
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    CHECK(store.authenticate("brachi", "secret") == created_id);
}

TEST_CASE("correct username with wrong password fails to authenticate") {
    InMemoryAccountStore store;
    REQUIRE(store.create_account("brachi", "secret").has_value());

    CHECK_FALSE(store.authenticate("brachi", "wrong").has_value());
}

TEST_CASE("a username that was never created fails to authenticate") {
    InMemoryAccountStore store;
    CHECK_FALSE(store.authenticate("ghost", "anything").has_value());
}

TEST_CASE("a freshly created account starts at the standard starting rating") {
    InMemoryAccountStore store;
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    CHECK(store.rating(*created_id) == constants::kStartingRating);
}

TEST_CASE("two accounts get distinct ids") {
    InMemoryAccountStore store;
    const std::optional<int> first_id = store.create_account("alice", "pw");
    const std::optional<int> second_id = store.create_account("bob", "pw");
    REQUIRE(first_id.has_value());
    REQUIRE(second_id.has_value());

    CHECK(*first_id != *second_id);
}

TEST_CASE("a positive rating delta increases the rating by exactly that amount") {
    InMemoryAccountStore store;
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    store.apply_rating_delta(*created_id, 25);

    CHECK(store.rating(*created_id) == constants::kStartingRating + 25);
}

TEST_CASE("a negative rating delta decreases the rating by exactly that amount") {
    InMemoryAccountStore store;
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    store.apply_rating_delta(*created_id, -25);

    CHECK(store.rating(*created_id) == constants::kStartingRating - 25);
}

TEST_CASE("applying a rating delta returns the new rating, not the old one") {
    InMemoryAccountStore store;
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    const int new_rating = store.apply_rating_delta(*created_id, 25);

    CHECK(new_rating == constants::kStartingRating + 25);
}

TEST_CASE("a zero rating delta leaves the rating unchanged") {
    InMemoryAccountStore store;
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    CHECK(store.apply_rating_delta(*created_id, 0) == constants::kStartingRating);
    CHECK(store.rating(*created_id) == constants::kStartingRating);
}

TEST_CASE("two sequential rating deltas on the same account accumulate") {
    InMemoryAccountStore store;
    const std::optional<int> created_id = store.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    store.apply_rating_delta(*created_id, 25);
    const int new_rating = store.apply_rating_delta(*created_id, -10);

    CHECK(new_rating == constants::kStartingRating + 15);
}

TEST_CASE("applying a rating delta to an unknown account id throws out_of_range") {
    InMemoryAccountStore store;
    CHECK_THROWS_AS(store.apply_rating_delta(999, 25), std::out_of_range);
}

TEST_CASE("reading the rating of an unknown account id throws out_of_range") {
    InMemoryAccountStore store;
    CHECK_THROWS_AS(store.rating(999), std::out_of_range);
}

TEST_CASE("a delta applied to one account leaves the other account alone") {
    InMemoryAccountStore store;
    const std::optional<int> first_id = store.create_account("alice", "pw");
    const std::optional<int> second_id = store.create_account("bob", "pw");
    REQUIRE(first_id.has_value());
    REQUIRE(second_id.has_value());

    store.apply_rating_delta(*first_id, 25);

    CHECK(store.rating(*second_id) == constants::kStartingRating);
}

}
