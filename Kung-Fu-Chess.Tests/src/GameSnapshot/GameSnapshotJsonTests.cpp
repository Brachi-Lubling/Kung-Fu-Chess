#include "ThirdParty/doctest.h"

#include "protocol/GameSnapshotJson.h"

using nlohmann::json;

TEST_SUITE("GameSnapshot::to_json") {

TEST_CASE("an empty snapshot serializes with empty arrays and null selected_w/selected_b") {
    GameSnapshot snapshot{ 0, 0, {}, false };

    json actual = snapshot;

    CHECK(actual == json{
        { "board_width", 0 },
        { "board_height", 0 },
        { "pieces", json::array() },
        { "is_game_over", false },
        { "winner", nullptr },
        { "score_w", 0 },
        { "score_b", 0 },
        { "move_history", json::array() },
        { "selected_w", nullptr },
        { "selected_b", nullptr },
    });
}

TEST_CASE("a non-trivial snapshot serializes pieces, move_history, and selected_w/selected_b") {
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
    snapshot.selected_w = Position{ 1, 2 };
    snapshot.selected_b = Position{ 0, 1 };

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
        { "winner", nullptr },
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
        { "selected_w", { { "x", 1 }, { "y", 2 } } },
        { "selected_b", { { "x", 0 }, { "y", 1 } } },
    });
}

}

TEST_SUITE("GameSnapshot::from_json") {

TEST_CASE("an empty snapshot round-trips through to_json and from_json, with selected_w/selected_b staying nullopt") {
    GameSnapshot original{ 0, 0, {}, false };

    GameSnapshot result = json(original).get<GameSnapshot>();

    CHECK(result.board_width == original.board_width);
    CHECK(result.board_height == original.board_height);
    CHECK(result.pieces.empty());
    CHECK(result.is_game_over == original.is_game_over);
    CHECK_FALSE(result.winner.has_value());
    CHECK(result.score_w == original.score_w);
    CHECK(result.score_b == original.score_b);
    CHECK(result.move_history.empty());
    CHECK_FALSE(result.selected_w.has_value());
    CHECK_FALSE(result.selected_b.has_value());
}

TEST_CASE("a snapshot with a winner round-trips through to_json and from_json") {
    GameSnapshot original{ 0, 0, {}, true };
    original.winner = Color::w;

    GameSnapshot result = json(original).get<GameSnapshot>();

    REQUIRE(result.winner.has_value());
    CHECK(*result.winner == Color::w);
}

TEST_CASE("a non-trivial snapshot round-trips its pieces, move_history, and selected_w/selected_b") {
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
    original.selected_w = Position{ 1, 2 };
    original.selected_b = Position{ 0, 1 };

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
    REQUIRE(result.selected_w.has_value());
    CHECK(*result.selected_w == Position{ 1, 2 });
    REQUIRE(result.selected_b.has_value());
    CHECK(*result.selected_b == Position{ 0, 1 });
}

TEST_CASE("a hand-written snapshot object with null selected_w/selected_b parses with both as nullopt") {
    json literal{
        { "board_width", 2 },
        { "board_height", 2 },
        { "pieces", json::array() },
        { "is_game_over", true },
        { "winner", nullptr },
        { "score_w", 1 },
        { "score_b", 2 },
        { "move_history", json::array() },
        { "selected_w", nullptr },
        { "selected_b", nullptr },
    };

    GameSnapshot result = literal.get<GameSnapshot>();

    CHECK(result.board_width == 2);
    CHECK(result.board_height == 2);
    CHECK(result.pieces.empty());
    CHECK(result.is_game_over);
    CHECK_FALSE(result.winner.has_value());
    CHECK(result.score_w == 1);
    CHECK(result.score_b == 2);
    CHECK(result.move_history.empty());
    CHECK_FALSE(result.selected_w.has_value());
    CHECK_FALSE(result.selected_b.has_value());
}

}
