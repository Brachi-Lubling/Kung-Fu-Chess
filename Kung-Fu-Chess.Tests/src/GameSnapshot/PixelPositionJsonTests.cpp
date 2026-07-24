#include "ThirdParty/doctest.h"

#include "protocol/GameSnapshotJson.h"

using nlohmann::json;

TEST_SUITE("PixelPosition::to_json") {

TEST_CASE("a pixel position serializes to an x/y object") {
    json actual = PixelPosition{ 120, 40 };

    CHECK(actual == json{ { "x", 120 }, { "y", 40 } });
}

} // TEST_SUITE

TEST_SUITE("PixelPosition::from_json") {

TEST_CASE("a pixel position round-trips through to_json and from_json") {
    PixelPosition original{ 120, 40 };

    PixelPosition result = json(original).get<PixelPosition>();

    CHECK(result.x == original.x);
    CHECK(result.y == original.y);
}

TEST_CASE("a hand-written x/y object parses into a pixel position") {
    json literal{ { "x", 200 }, { "y", 15 } };

    PixelPosition result = literal.get<PixelPosition>();

    CHECK(result.x == 200);
    CHECK(result.y == 15);
}

} // TEST_SUITE
