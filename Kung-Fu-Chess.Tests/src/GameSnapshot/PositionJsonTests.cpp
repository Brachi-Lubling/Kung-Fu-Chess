#include "ThirdParty/doctest.h"

#include "protocol/GameSnapshotJson.h"

using nlohmann::json;

TEST_SUITE("Position::to_json") {

TEST_CASE("a position serializes to an x/y object") {
    json actual = Position{ 3, 5 };

    CHECK(actual == json{ { "x", 3 }, { "y", 5 } });
}

} // TEST_SUITE

TEST_SUITE("Position::from_json") {

TEST_CASE("a position round-trips through to_json and from_json") {
    Position original{ 3, 5 };

    Position result = json(original).get<Position>();

    CHECK(result.x == original.x);
    CHECK(result.y == original.y);
}

TEST_CASE("a hand-written x/y object parses into a position") {
    json literal{ { "x", 7 }, { "y", -2 } };

    Position result = literal.get<Position>();

    CHECK(result.x == 7);
    CHECK(result.y == -2);
}

} // TEST_SUITE
