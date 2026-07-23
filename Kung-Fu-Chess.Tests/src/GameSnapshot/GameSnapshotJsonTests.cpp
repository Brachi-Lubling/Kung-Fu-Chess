#include "ThirdParty/doctest.h"

#include "GameSnapshotJson.h"

using nlohmann::json;

TEST_SUITE("GameSnapshot::to_json") {

TEST_CASE("an empty snapshot serializes with empty arrays and a null selected") {
    GameSnapshot snapshot{ 0, 0, {}, false };

    json actual = snapshot;

    CHECK(actual == json{
        { "board_width", 0 },
        { "board_height", 0 },
        { "pieces", json::array() },
        { "is_game_over", false },
        { "score_w", 0 },
        { "score_b", 0 },
        { "move_history", json::array() },
        { "selected", nullptr },
    });
}

TEST_CASE("a non-trivial snapshot serializes pieces, move_history, and selected") {
    GameSnapshot snapshot;
    snapshot.board_width = 3;
    snapshot.board_height = 3;
    snapshot.pieces = {
        PieceSnapshot{ PieceType::K, Color::w, { 0, 0 }, { 0, 0 }, 1.0, PieceState::idle, 0.0 },
        PieceSnapshot{ PieceType::P, Color::b, { 60, 0 }, { 60, 60 }, 0.5, PieceState::move, 0.0 },
    };
    snapshot.is_game_over = false;
    snapshot.score_w = 3;
    snapshot.score_b = 0;
    snapshot.move_history = { MoveRecord{ PieceType::P, Color::b, { 1, 0 }, { 1, 2 } } };
    snapshot.selected = Position{ 1, 2 };

    json actual = snapshot;

    CHECK(actual == json{
        { "board_width", 3 },
        { "board_height", 3 },
        { "pieces", json::array({
            json{
                { "type", "K" },
                { "color", "w" },
                { "pixels_location", { { "x", 0 }, { "y", 0 } } },
                { "target_pixels_location", { { "x", 0 }, { "y", 0 } } },
                { "progress", 1.0 },
                { "state", "idle" },
                { "cooldown_progress", 0.0 },
            },
            json{
                { "type", "P" },
                { "color", "b" },
                { "pixels_location", { { "x", 60 }, { "y", 0 } } },
                { "target_pixels_location", { { "x", 60 }, { "y", 60 } } },
                { "progress", 0.5 },
                { "state", "move" },
                { "cooldown_progress", 0.0 },
            },
        }) },
        { "is_game_over", false },
        { "score_w", 3 },
        { "score_b", 0 },
        { "move_history", json::array({
            json{
                { "type", "P" },
                { "color", "b" },
                { "source", { { "x", 1 }, { "y", 0 } } },
                { "destination", { { "x", 1 }, { "y", 2 } } },
            },
        }) },
        { "selected", { { "x", 1 }, { "y", 2 } } },
    });
}

} // TEST_SUITE

TEST_SUITE("GameSnapshot::from_json") {

TEST_CASE("an empty snapshot round-trips through to_json and from_json, with selected staying nullopt") {
    GameSnapshot original{ 0, 0, {}, false };

    GameSnapshot result = json(original).get<GameSnapshot>();

    CHECK(result.board_width == original.board_width);
    CHECK(result.board_height == original.board_height);
    CHECK(result.pieces.empty());
    CHECK(result.is_game_over == original.is_game_over);
    CHECK(result.score_w == original.score_w);
    CHECK(result.score_b == original.score_b);
    CHECK(result.move_history.empty());
    CHECK_FALSE(result.selected.has_value());
}

TEST_CASE("a non-trivial snapshot round-trips its pieces, move_history, and selected") {
    GameSnapshot original;
    original.board_width = 3;
    original.board_height = 3;
    original.pieces = {
        PieceSnapshot{ PieceType::K, Color::w, { 0, 0 }, { 0, 0 }, 1.0, PieceState::idle, 0.0 },
        PieceSnapshot{ PieceType::P, Color::b, { 60, 0 }, { 60, 60 }, 0.5, PieceState::move, 0.0 },
    };
    original.is_game_over = false;
    original.score_w = 3;
    original.score_b = 0;
    original.move_history = { MoveRecord{ PieceType::P, Color::b, { 1, 0 }, { 1, 2 } } };
    original.selected = Position{ 1, 2 };

    GameSnapshot result = json(original).get<GameSnapshot>();

    CHECK(result.board_width == original.board_width);
    CHECK(result.board_height == original.board_height);
    REQUIRE(result.pieces.size() == 2);
    CHECK(result.pieces[0].type == PieceType::K);
    CHECK(result.pieces[1].type == PieceType::P);
    CHECK(result.pieces[1].state == PieceState::move);
    REQUIRE(result.move_history.size() == 1);
    CHECK(result.move_history[0].source == Position{ 1, 0 });
    CHECK(result.move_history[0].destination == Position{ 1, 2 });
    REQUIRE(result.selected.has_value());
    CHECK(*result.selected == Position{ 1, 2 });
}

TEST_CASE("a hand-written snapshot object with a null selected parses with selected as nullopt") {
    json literal{
        { "board_width", 2 },
        { "board_height", 2 },
        { "pieces", json::array() },
        { "is_game_over", true },
        { "score_w", 1 },
        { "score_b", 2 },
        { "move_history", json::array() },
        { "selected", nullptr },
    };

    GameSnapshot result = literal.get<GameSnapshot>();

    CHECK(result.board_width == 2);
    CHECK(result.board_height == 2);
    CHECK(result.pieces.empty());
    CHECK(result.is_game_over);
    CHECK(result.score_w == 1);
    CHECK(result.score_b == 2);
    CHECK(result.move_history.empty());
    CHECK_FALSE(result.selected.has_value());
}

} // TEST_SUITE
