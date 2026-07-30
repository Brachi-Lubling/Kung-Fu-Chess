#include "ThirdParty/doctest.h"

#include "protocol/ShardEnvelope.h"

TEST_SUITE("ShardEnvelope") {

TEST_CASE("to_line prefixes a multi-token payload with the connection id") {
    CHECK(ShardEnvelope(42, "click 3 4").to_line() == "42 click 3 4");
}

TEST_CASE("to_line prefixes a single-token payload with the connection id") {
    CHECK(ShardEnvelope(2, "play").to_line() == "2 play");
}

TEST_CASE("to_line round-trips an empty payload") {
    CHECK(ShardEnvelope(7, "").to_line() == "7 ");
}

TEST_CASE("from_line is the inverse of to_line") {
    CHECK(ShardEnvelope::from_line("42 click 3 4") == ShardEnvelope(42, "click 3 4"));
    CHECK(ShardEnvelope::from_line("2 play") == ShardEnvelope(2, "play"));
    CHECK(ShardEnvelope::from_line("7 ") == ShardEnvelope(7, ""));
}

TEST_CASE("from_line parses the max representable connection id") {
    std::optional<ShardEnvelope> envelope = ShardEnvelope::from_line("18446744073709551615 x");

    REQUIRE(envelope.has_value());
    CHECK(*envelope == ShardEnvelope(18446744073709551615ULL, "x"));
}

TEST_CASE("from_line rejects malformed input without throwing") {
    SUBCASE("missing separator") {
        CHECK_FALSE(ShardEnvelope::from_line("7").has_value());
    }
    SUBCASE("blank line") {
        CHECK_FALSE(ShardEnvelope::from_line("").has_value());
    }
    SUBCASE("non-numeric id") {
        CHECK_FALSE(ShardEnvelope::from_line("abc click 3 4").has_value());
    }
    SUBCASE("negative id") {
        CHECK_FALSE(ShardEnvelope::from_line("-1 click 3 4").has_value());
    }
    SUBCASE("id overflowing uint64_t") {
        CHECK_FALSE(ShardEnvelope::from_line("99999999999999999999 x").has_value());
    }
}

}
