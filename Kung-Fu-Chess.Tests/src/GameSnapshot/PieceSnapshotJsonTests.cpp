#include "ThirdParty/doctest.h"

#include "protocol/GameSnapshotJson.h"

using nlohmann::json;

TEST_SUITE("PieceSnapshot::to_json") {

TEST_CASE("a piece snapshot serializes all its fields") {
    PieceSnapshot piece{ PieceType::Q, Color::b, { 10, 20 }, { 30, 40 }, 0.5, PieceState::move, 0.75 };

    json actual = piece;

    CHECK(actual == json{
        { "type", "Q" },
        { "color", "b" },
        { "pixels_location", { { "x", 10 }, { "y", 20 } } },
        { "target_pixels_location", { { "x", 30 }, { "y", 40 } } },
        { "progress", 0.5 },
        { "state", "move" },
        { "cooldown_progress", 0.75 },
    });
}

} // TEST_SUITE

TEST_SUITE("PieceSnapshot::from_json") {

TEST_CASE("a piece snapshot round-trips through to_json and from_json") {
    PieceSnapshot original{ PieceType::Q, Color::b, { 10, 20 }, { 30, 40 }, 0.5, PieceState::move, 0.75 };

    PieceSnapshot result = json(original).get<PieceSnapshot>();

    CHECK(result.type == original.type);
    CHECK(result.color == original.color);
    CHECK(result.pixels_location.x == original.pixels_location.x);
    CHECK(result.pixels_location.y == original.pixels_location.y);
    CHECK(result.target_pixels_location.x == original.target_pixels_location.x);
    CHECK(result.target_pixels_location.y == original.target_pixels_location.y);
    CHECK(result.progress == original.progress);
    CHECK(result.state == original.state);
    CHECK(result.cooldown_progress == original.cooldown_progress);
}

TEST_CASE("a hand-written piece snapshot object parses into a piece snapshot") {
    json literal{
        { "type", "N" },
        { "color", "w" },
        { "pixels_location", { { "x", 1 }, { "y", 2 } } },
        { "target_pixels_location", { { "x", 1 }, { "y", 2 } } },
        { "progress", 1.0 },
        { "state", "idle" },
        { "cooldown_progress", 0.0 },
    };

    PieceSnapshot result = literal.get<PieceSnapshot>();

    CHECK(result.type == PieceType::N);
    CHECK(result.color == Color::w);
    CHECK(result.pixels_location.x == 1);
    CHECK(result.pixels_location.y == 2);
    CHECK(result.target_pixels_location.x == 1);
    CHECK(result.target_pixels_location.y == 2);
    CHECK(result.progress == 1.0);
    CHECK(result.state == PieceState::idle);
    CHECK(result.cooldown_progress == 0.0);
}

} // TEST_SUITE
