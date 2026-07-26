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

TEST_SUITE("GameEngine::promotion") {

TEST_CASE("a white pawn reaching the last row becomes a queen") {
    GameEngine engine(Parser::parse_board({
        ".  .",
        "wP .",
        ".  .",
    }));
    engine.request_move(Position{ 0, 1 }, Position{ 0, 0 });

    engine.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(engine) == "wQ .\n. .\n. .\n");
}

TEST_CASE("a black pawn reaching the last row becomes a queen") {
    GameEngine engine(Parser::parse_board({
        ".  .",
        "bP .",
        ".  .",
    }));
    engine.request_move(Position{ 0, 1 }, Position{ 0, 2 });

    engine.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(engine) == ". .\n. .\nbQ .\n");
}

TEST_CASE("a pawn short of the last row does not get promoted") {
    GameEngine engine(Parser::parse_board({
        ".  .",
        ".  .",
        "wP .",
    }));
    engine.request_move(Position{ 0, 2 }, Position{ 0, 1 });

    engine.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(engine) == ". .\nwP .\n. .\n");
}

TEST_CASE("a promoted pawn capturing the enemy king still ends the game") {
    GameEngine engine(Parser::parse_board({
        ".  bK",
        "wP .",
    }));
    engine.request_move(Position{ 0, 1 }, Position{ 1, 0 });

    engine.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK(engine.game_over());
    CHECK(board_of(engine) == ". wQ\n. .\n");
}

}
