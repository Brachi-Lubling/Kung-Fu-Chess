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

TEST_SUITE("GameEngine::jump") {

TEST_CASE("a jump lands on the same square when nothing arrives") {
    GameEngine engine(Parser::parse_board({
        ". . .",
        ". wK .",
        ". . .",
    }));
    engine.request_jump(Position{ 1, 1 });

    engine.wait(GameEngine::kJumpDurationMs);
    CHECK(board_of(engine) == ". . .\n. wK .\n. . .\n");
}

TEST_CASE("an airborne piece captures an enemy that arrives during the jump") {
    GameEngine engine(Parser::parse_board({
        ".  .  .",
        "wK bR .",
        ".  .  .",
    }));
    engine.request_jump(Position{ 0, 1 });
    engine.request_move(Position{ 1, 1 }, Position{ 0, 1 });

    engine.wait(GameEngine::kJumpDurationMs);
    CHECK(board_of(engine) == ". . .\nwK . .\n. . .\n");
}

TEST_CASE("a jump after the piece was already captured does not save it") {
    GameEngine engine(Parser::parse_board({
        ".  .  .",
        "wK bR .",
        ".  .  .",
    }));
    engine.request_move(Position{ 1, 1 }, Position{ 0, 1 });
    engine.wait(GameEngine::kDefaultMoveMsPerCell);

    engine.request_jump(Position{ 0, 1 });
    CHECK(board_of(engine) == ". . .\nbR . .\n. . .\n");
}

TEST_CASE("an enemy arriving after the jump lands captures the piece normally") {
    GameEngine engine(Parser::parse_board({
        ".  . . .",
        "wK . . bR",
        ".  . . .",
    }));
    engine.request_jump(Position{ 0, 1 });
    engine.request_move(Position{ 3, 1 }, Position{ 0, 1 });
    engine.wait(GameEngine::kJumpDurationMs);

    engine.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(engine) == ". . . .\nbR . . .\n. . . .\n");
}

TEST_CASE("a moving piece cannot jump") {
    GameEngine engine(Parser::parse_board({ "wR . ." }));
    engine.request_move(Position{ 0, 0 }, Position{ 2, 0 });
    engine.wait(500);

    CHECK_FALSE(engine.request_jump(Position{ 0, 0 }));
    engine.wait(1500);
    CHECK(board_of(engine) == ". . wR\n");
}

TEST_CASE("an airborne piece does not affect a friendly piece") {
    GameEngine engine(Parser::parse_board({
        ".  .  .",
        "wK wR .",
        ".  .  .",
    }));
    engine.request_jump(Position{ 0, 1 });
    CHECK_FALSE(engine.request_move(Position{ 1, 1 }, Position{ 0, 1 }));

    engine.wait(GameEngine::kJumpDurationMs);
    CHECK(board_of(engine) == ". . .\nwK wR .\n. . .\n");
}


TEST_CASE("jumping an empty cell does nothing") {
    GameEngine engine(Parser::parse_board({
        ". .",
        ". .",
    }));
    CHECK_FALSE(engine.request_jump(Position{ 1, 0 }));
    engine.wait(GameEngine::kJumpDurationMs);
    CHECK(board_of(engine) == ". .\n. .\n");
}

TEST_CASE("jumping is ignored once the game is over") {
    GameEngine engine(Parser::parse_board({ "wR bK" }));
    engine.request_move(Position{ 0, 0 }, Position{ 1, 0 });
    engine.wait(GameEngine::kDefaultMoveMsPerCell);
    REQUIRE(engine.game_over());

    CHECK_FALSE(engine.request_jump(Position{ 1, 0 }));
    engine.wait(GameEngine::kJumpDurationMs);
    CHECK(board_of(engine) == ". wR\n");
}


TEST_CASE("an airborne piece cannot be moved") {
    GameEngine engine(Parser::parse_board({ "wR . ." }));
    engine.request_jump(Position{ 0, 0 });
    CHECK_FALSE(engine.request_move(Position{ 0, 0 }, Position{ 2, 0 }));

    engine.wait(GameEngine::kJumpDurationMs);
    CHECK(board_of(engine) == "wR . .\n");
}

TEST_CASE("no stale airborne record protects a cell after the window ends") {
    GameEngine engine(Parser::parse_board({
        ".  . . .",
        "wK . . bR",
        ".  . . .",
    }));
    engine.request_jump(Position{ 0, 1 });
    engine.wait(GameEngine::kJumpDurationMs);
    engine.request_move(Position{ 3, 1 }, Position{ 0, 1 });

    engine.wait(3 * GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(engine) == ". . . .\nbR . . .\n. . . .\n");
}

}
