#include "ThirdParty/doctest.h"

#include "auth/AccountQueryReply.h"

TEST_SUITE("AccountQueryReply") {

TEST_CASE("ok carries its rating") {
    AccountQueryReply reply = AccountQueryReply::ok(1200);

    CHECK(reply.kind() == AccountQueryReply::Kind::ok);
    CHECK(reply.rating() == 1200);
    CHECK(reply.message() == std::nullopt);
}

TEST_CASE("not_found carries nothing") {
    AccountQueryReply reply = AccountQueryReply::not_found();

    CHECK(reply.kind() == AccountQueryReply::Kind::not_found);
    CHECK(reply.rating() == std::nullopt);
    CHECK(reply.message() == std::nullopt);
}

TEST_CASE("error carries its message") {
    AccountQueryReply reply = AccountQueryReply::error("no such column: rating");

    CHECK(reply.kind() == AccountQueryReply::Kind::error);
    CHECK(reply.message() == "no such column: rating");
    CHECK(reply.rating() == std::nullopt);
}

TEST_CASE("replies of the same kind and fields are equal") {
    CHECK(AccountQueryReply::ok(1200) == AccountQueryReply::ok(1200));
    CHECK(AccountQueryReply::not_found() == AccountQueryReply::not_found());
    CHECK(AccountQueryReply::error("boom") == AccountQueryReply::error("boom"));
}

TEST_CASE("replies differing in kind are not equal") {
    CHECK_FALSE(AccountQueryReply::ok(1200) == AccountQueryReply::not_found());
}

TEST_CASE("ok replies differing in rating are not equal") {
    CHECK_FALSE(AccountQueryReply::ok(1200) == AccountQueryReply::ok(1300));
}

TEST_CASE("error replies differing in message are not equal") {
    CHECK_FALSE(AccountQueryReply::error("a") == AccountQueryReply::error("b"));
}

TEST_CASE("to_line encodes every kind") {
    CHECK(AccountQueryReply::ok(1200).to_line() == "account_query_ok 1200");
    CHECK(AccountQueryReply::not_found().to_line() == "account_query_not_found");
    CHECK(AccountQueryReply::error("no such column: rating").to_line() ==
          "account_query_error no such column: rating");
}

TEST_CASE("from_line is the inverse of to_line for every kind, including a multi-word error message") {
    CHECK(AccountQueryReply::from_line("account_query_ok 1200") == AccountQueryReply::ok(1200));
    CHECK(AccountQueryReply::from_line("account_query_not_found") == AccountQueryReply::not_found());
    CHECK(AccountQueryReply::from_line("account_query_error no such column: rating") ==
          AccountQueryReply::error("no such column: rating"));
}

TEST_CASE("from_line rejects malformed or unknown input without throwing") {
    SUBCASE("missing argument") {
        CHECK_FALSE(AccountQueryReply::from_line("account_query_ok").has_value());
    }
    SUBCASE("non-numeric rating") {
        CHECK_FALSE(AccountQueryReply::from_line("account_query_ok x").has_value());
    }
    SUBCASE("not_found with a trailing argument") {
        CHECK_FALSE(AccountQueryReply::from_line("account_query_not_found extra").has_value());
    }
    SUBCASE("error with no message") {
        CHECK_FALSE(AccountQueryReply::from_line("account_query_error").has_value());
    }
    SUBCASE("unknown command") {
        CHECK_FALSE(AccountQueryReply::from_line("foo 1200").has_value());
    }
    SUBCASE("blank line") {
        CHECK_FALSE(AccountQueryReply::from_line("").has_value());
    }
}

}
