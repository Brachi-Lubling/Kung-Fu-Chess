#include "ThirdParty/doctest.h"

#include "protocol/RequestEnvelope.h"

TEST_SUITE("RequestEnvelope") {

TEST_CASE("to_line prefixes a multi-token payload with the request id") {
    CHECK(RequestEnvelope("local:1", "login alice pw").to_line() == "local:1 login alice pw");
}

TEST_CASE("to_line prefixes a single-token payload with the request id") {
    CHECK(RequestEnvelope("local:2", "rating").to_line() == "local:2 rating");
}

TEST_CASE("to_line round-trips an empty payload") {
    CHECK(RequestEnvelope("local:3", "").to_line() == "local:3 ");
}

TEST_CASE("from_line is the inverse of to_line") {
    CHECK(RequestEnvelope::from_line("local:1 login alice pw") == RequestEnvelope("local:1", "login alice pw"));
    CHECK(RequestEnvelope::from_line("local:2 rating") == RequestEnvelope("local:2", "rating"));
    CHECK(RequestEnvelope::from_line("local:3 ") == RequestEnvelope("local:3", ""));
}

TEST_CASE("from_line rejects malformed input without throwing") {
    SUBCASE("missing separator") {
        CHECK_FALSE(RequestEnvelope::from_line("local:1").has_value());
    }
    SUBCASE("blank line") {
        CHECK_FALSE(RequestEnvelope::from_line("").has_value());
    }
    SUBCASE("blank request id") {
        CHECK_FALSE(RequestEnvelope::from_line(" login alice pw").has_value());
    }
}

}
