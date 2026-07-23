#include "ThirdParty/doctest.h"

#include "RoomIdUtils.h"

TEST_SUITE("RoomIdUtils::from_resource") {

TEST_CASE("a leading slash is stripped from the resource") {
    CHECK(RoomIdUtils::from_resource("/abc123") == "abc123");
}

TEST_CASE("a resource with no leading slash is left unchanged") {
    CHECK(RoomIdUtils::from_resource("abc123") == "abc123");
}

TEST_CASE("a bare root path is rejected") {
    CHECK_FALSE(RoomIdUtils::from_resource("/").has_value());
}

TEST_CASE("an empty string is rejected") {
    CHECK_FALSE(RoomIdUtils::from_resource("").has_value());
}

TEST_CASE("a trailing query string is stripped before validating") {
    CHECK(RoomIdUtils::from_resource("/room1?x=1") == "room1");
}

TEST_CASE("a query string on an otherwise-empty id is still rejected") {
    CHECK_FALSE(RoomIdUtils::from_resource("/?x=1").has_value());
}

}
