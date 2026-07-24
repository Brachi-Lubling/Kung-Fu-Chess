#include "ThirdParty/doctest.h"

#include "protocol/GameSnapshotJson.h"

using nlohmann::json;

TEST_SUITE("MoveRecord::to_json") {

TEST_CASE("a move record serializes its type, color, source, and destination") {
    MoveRecord move{ PieceType::R, Color::w, { 0, 0 }, { 0, 2 } };

    json actual = move;

    CHECK(actual == json{
        { "type", "R" },
        { "color", "w" },
        { "source", { { "x", 0 }, { "y", 0 } } },
        { "destination", { { "x", 0 }, { "y", 2 } } },
    });
}

} // TEST_SUITE

TEST_SUITE("MoveRecord::from_json") {

TEST_CASE("a move record round-trips through to_json and from_json") {
    MoveRecord original{ PieceType::R, Color::w, { 0, 0 }, { 0, 2 } };

    MoveRecord result = json(original).get<MoveRecord>();

    CHECK(result.type == original.type);
    CHECK(result.color == original.color);
    CHECK(result.source == original.source);
    CHECK(result.destination == original.destination);
}

TEST_CASE("a hand-written move record object parses into a move record") {
    json literal{
        { "type", "P" },
        { "color", "b" },
        { "source", { { "x", 4 }, { "y", 6 } } },
        { "destination", { { "x", 4 }, { "y", 5 } } },
    };

    MoveRecord result = literal.get<MoveRecord>();

    CHECK(result.type == PieceType::P);
    CHECK(result.color == Color::b);
    CHECK(result.source == Position{ 4, 6 });
    CHECK(result.destination == Position{ 4, 5 });
}

} // TEST_SUITE
