#include "ThirdParty/doctest.h"

#include <sstream>

#include "engine/GameEngine.h"
#include "protocol/Parser.h"

namespace {

std::string board_of(const GameEngine& engine) {
    std::ostringstream oss;
    engine.print(oss);
    return oss.str();
}

}

TEST_SUITE("GameEngine::game_over") {

TEST_CASE("the game is not over before any king is captured") {
    GameEngine engine(Parser::parse_board({ "wR . bK" }));
    CHECK_FALSE(engine.game_over());
    CHECK_FALSE(engine.winner().has_value());
}

TEST_CASE("forfeit ends the game and records the given color as the winner") {
    GameEngine engine(Parser::parse_board({ "wR . bK" }));
    engine.forfeit(Color::b);
    CHECK(engine.game_over());
    CHECK(engine.winner() == Color::b);
}

TEST_CASE("capturing the enemy king ends the game once the move settles") {
    GameEngine engine(Parser::parse_board({ "wR . bK" }));
    engine.request_move(Position{ 0, 0 }, Position{ 2, 0 });

    CHECK_FALSE(engine.game_over());
    engine.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    CHECK(engine.game_over());
    CHECK(engine.winner() == Color::w);
    CHECK(board_of(engine) == ". . wR\n");
}

TEST_CASE("two kings captured in the same wait call leave the game over with no winner") {
    GameEngine engine(Parser::parse_board({
        "wR . bK",
        ".  .  .",
        "bR . wK",
    }));
    engine.request_move(Position{ 0, 0 }, Position{ 2, 0 });
    engine.request_move(Position{ 0, 2 }, Position{ 2, 2 });

    CHECK_FALSE(engine.game_over());
    engine.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    CHECK(engine.game_over());
    CHECK_FALSE(engine.winner().has_value());
}

TEST_CASE("a king capture already in flight when the game ends does not overwrite the earlier winner") {
    GameEngine engine(Parser::parse_board({
        "wR . bK .  .",
        ".  .  .  .  .",
        "bR .  .  .  wK",
    }));
    engine.request_move(Position{ 0, 0 }, Position{ 2, 0 });
    engine.request_move(Position{ 0, 2 }, Position{ 4, 2 });

    engine.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    CHECK(engine.game_over());
    CHECK(engine.winner() == Color::w);

    engine.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    CHECK(engine.winner() == Color::w);
}

TEST_CASE("capturing a non-king piece does not end the game") {
    GameEngine engine(Parser::parse_board({ "wR . bR" }));
    engine.request_move(Position{ 0, 0 }, Position{ 2, 0 });

    engine.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    CHECK_FALSE(engine.game_over());
}

TEST_CASE("once the game is over, further move requests are ignored") {
    GameEngine engine(Parser::parse_board({ "wR . bK", "wN . ." }));
    engine.request_move(Position{ 0, 0 }, Position{ 2, 0 });
    engine.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    REQUIRE(engine.game_over());

    CHECK_FALSE(engine.request_move(Position{ 0, 1 }, Position{ 0, 0 }));
    CHECK(board_of(engine) == ". . wR\nwN . .\n");
}

TEST_CASE("once the game is over, a piece that would otherwise be selectable is no longer selectable") {
    GameEngine engine(Parser::parse_board({ "wR . bK", "wN . ." }));
    CHECK(engine.is_selectable(Position{ 0, 1 }));

    engine.request_move(Position{ 0, 0 }, Position{ 2, 0 });
    engine.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    REQUIRE(engine.game_over());

    CHECK_FALSE(engine.is_selectable(Position{ 0, 1 }));
}

TEST_CASE("a move already in flight when the game ends still settles on the board") {
    GameEngine engine(Parser::parse_board({
        "wR .  bK .",
        ".  .  .  .",
        "wN .  .  .",
        ".  .  .  .",
    }));
    engine.request_move(Position{ 0, 0 }, Position{ 2, 0 });
    engine.request_move(Position{ 0, 2 }, Position{ 2, 3 });

    engine.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    CHECK(engine.game_over());
    CHECK(board_of(engine) == ". . wR .\n. . . .\n. . . .\n. . wN .\n");
}

TEST_CASE("a king arriving on a cell guarded by a still-airborne enemy piece is destroyed and ends the game") {
    GameEngine engine(Parser::parse_board({ "wK bR" }));
    engine.request_jump(Position{ 1, 0 });
    engine.request_move(Position{ 0, 0 }, Position{ 1, 0 });

    CHECK_FALSE(engine.game_over());

    engine.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK(engine.game_over());
    CHECK(board_of(engine) == ". bR\n");
}

TEST_CASE("a normal capture and an airborne-guard capture settle independently within the same wait") {
    GameEngine engine(Parser::parse_board({ "wR bN . wQ bQ" }));
    engine.request_jump(Position{ 4, 0 });

    engine.request_move(Position{ 0, 0 }, Position{ 1, 0 });
    engine.request_move(Position{ 3, 0 }, Position{ 4, 0 });

    engine.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK_FALSE(engine.game_over());
    CHECK(board_of(engine) == ". wR . . bQ\n");
}

}
