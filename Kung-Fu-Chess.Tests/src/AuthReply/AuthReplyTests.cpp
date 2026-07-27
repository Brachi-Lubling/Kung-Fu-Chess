#include "ThirdParty/doctest.h"

#include "auth/AuthReply.h"

TEST_SUITE("AuthReply") {

TEST_CASE("ok carries its account_id and rating") {
    AuthReply reply = AuthReply::ok(7, 1200);

    CHECK(reply.kind() == AuthReply::Kind::ok);
    CHECK(reply.account_id() == 7);
    CHECK(reply.rating() == 1200);
    CHECK(reply.reason() == std::nullopt);
}

TEST_CASE("fail carries its reason") {
    AuthReply reply = AuthReply::fail(AuthReply::Reason::bad_credentials);

    CHECK(reply.kind() == AuthReply::Kind::fail);
    CHECK(reply.reason() == AuthReply::Reason::bad_credentials);
    CHECK(reply.account_id() == std::nullopt);
    CHECK(reply.rating() == std::nullopt);
}

TEST_CASE("ok replies with the same account_id and rating are equal") {
    CHECK(AuthReply::ok(7, 1200) == AuthReply::ok(7, 1200));
}

TEST_CASE("ok replies differing in account_id are not equal") {
    CHECK_FALSE(AuthReply::ok(7, 1200) == AuthReply::ok(8, 1200));
}

TEST_CASE("ok replies differing in rating are not equal") {
    CHECK_FALSE(AuthReply::ok(7, 1200) == AuthReply::ok(7, 1300));
}

TEST_CASE("an ok and a fail are never equal") {
    CHECK_FALSE(AuthReply::ok(7, 1200) == AuthReply::fail(AuthReply::Reason::bad_credentials));
}

TEST_CASE("fail replies with the same reason are equal") {
    CHECK(AuthReply::fail(AuthReply::Reason::bad_credentials) == AuthReply::fail(AuthReply::Reason::bad_credentials));
}

TEST_CASE("fail replies differing in reason are not equal") {
    CHECK_FALSE(AuthReply::fail(AuthReply::Reason::bad_credentials) == AuthReply::fail(AuthReply::Reason::username_taken));
}


TEST_CASE("to_line encodes ok") {
    CHECK(AuthReply::ok(7, 1200).to_line() == "auth_ok 7 1200");
}

TEST_CASE("to_line encodes fail") {
    CHECK(AuthReply::fail(AuthReply::Reason::bad_credentials).to_line() == "auth_fail bad_credentials");
}

TEST_CASE("from_line is the inverse of to_line for ok") {
    CHECK(AuthReply::from_line("auth_ok 7 1200") == AuthReply::ok(7, 1200));
}

TEST_CASE("from_line is the inverse of to_line for fail") {
    CHECK(AuthReply::from_line("auth_fail bad_credentials") == AuthReply::fail(AuthReply::Reason::bad_credentials));
}

TEST_CASE("a reason this build does not know is kept as unknown rather than dropped") {
    std::optional<AuthReply> reply = AuthReply::from_line("auth_fail account_locked");
    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::fail);
    CHECK(reply->reason() == AuthReply::Reason::unknown);
}

TEST_CASE("from_line rejects malformed or unknown input without throwing") {
    SUBCASE("missing argument") {
        CHECK_FALSE(AuthReply::from_line("auth_ok 7").has_value());
    }
    SUBCASE("non-numeric account_id") {
        CHECK_FALSE(AuthReply::from_line("auth_ok x 1200").has_value());
    }
    SUBCASE("non-numeric rating") {
        CHECK_FALSE(AuthReply::from_line("auth_ok 7 x").has_value());
    }
    SUBCASE("extra token") {
        CHECK_FALSE(AuthReply::from_line("auth_ok 7 1200 extra").has_value());
    }
    SUBCASE("unknown command") {
        CHECK_FALSE(AuthReply::from_line("foo 7 1200").has_value());
    }
    SUBCASE("blank line") {
        CHECK_FALSE(AuthReply::from_line("").has_value());
    }
}

}
