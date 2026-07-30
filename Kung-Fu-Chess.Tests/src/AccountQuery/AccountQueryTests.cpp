#include "ThirdParty/doctest.h"

#include "auth/AccountQuery.h"

TEST_SUITE("AccountQuery") {

TEST_CASE("rating carries its account_id") {
    AccountQuery query = AccountQuery::rating(7);

    CHECK(query.kind() == AccountQuery::Kind::rating);
    CHECK(query.account_id() == 7);
    CHECK(query.delta() == std::nullopt);
}

TEST_CASE("apply_rating_delta carries its account_id and delta") {
    AccountQuery query = AccountQuery::apply_rating_delta(7, -16);

    CHECK(query.kind() == AccountQuery::Kind::apply_rating_delta);
    CHECK(query.account_id() == 7);
    CHECK(query.delta() == -16);
}

TEST_CASE("queries of the same kind and fields are equal") {
    CHECK(AccountQuery::rating(7) == AccountQuery::rating(7));
    CHECK(AccountQuery::apply_rating_delta(7, 16) == AccountQuery::apply_rating_delta(7, 16));
}

TEST_CASE("queries differing in kind are not equal") {
    CHECK_FALSE(AccountQuery::rating(7) == AccountQuery::apply_rating_delta(7, 0));
}

TEST_CASE("queries differing in account_id are not equal") {
    CHECK_FALSE(AccountQuery::rating(7) == AccountQuery::rating(8));
}

TEST_CASE("queries differing in delta are not equal") {
    CHECK_FALSE(AccountQuery::apply_rating_delta(7, 16) == AccountQuery::apply_rating_delta(7, -16));
}

TEST_CASE("to_line encodes rating/apply_rating_delta") {
    CHECK(AccountQuery::rating(7).to_line() == "account_rating 7");
    CHECK(AccountQuery::apply_rating_delta(7, -16).to_line() == "account_apply_rating_delta 7 -16");
}

TEST_CASE("from_line is the inverse of to_line for every kind") {
    CHECK(AccountQuery::from_line("account_rating 7") == AccountQuery::rating(7));
    CHECK(AccountQuery::from_line("account_apply_rating_delta 7 -16") == AccountQuery::apply_rating_delta(7, -16));
}

TEST_CASE("from_line rejects malformed or unknown input without throwing") {
    SUBCASE("missing argument") {
        CHECK_FALSE(AccountQuery::from_line("account_rating").has_value());
    }
    SUBCASE("non-numeric account_id") {
        CHECK_FALSE(AccountQuery::from_line("account_rating x").has_value());
    }
    SUBCASE("extra token") {
        CHECK_FALSE(AccountQuery::from_line("account_rating 7 extra").has_value());
    }
    SUBCASE("unknown command") {
        CHECK_FALSE(AccountQuery::from_line("foo 7").has_value());
    }
    SUBCASE("blank line") {
        CHECK_FALSE(AccountQuery::from_line("").has_value());
    }
}

}
