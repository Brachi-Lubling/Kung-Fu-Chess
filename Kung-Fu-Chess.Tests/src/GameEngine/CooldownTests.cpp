#include "ThirdParty/doctest.h"

#include <sstream>

#include "board/Board.h"
#include "engine/GameEngine.h"
#include "protocol/Parser.h"

namespace {

std::string board_of(const GameEngine& engine) {
    std::ostringstream oss;
    engine.print(oss);
    return oss.str();
}

}

TEST_SUITE("GameEngine::cooldown") {


TEST_CASE("a piece on cooldown is not selectable") {
    Board board(1, 1);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R, 1000 });
    GameEngine engine(std::move(board));

    CHECK_FALSE(engine.is_selectable(Position{ 0, 0 }));
}

TEST_CASE("a piece not on cooldown remains selectable") {
    Board board(1, 1);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R });
    GameEngine engine(std::move(board));

    CHECK(engine.is_selectable(Position{ 0, 0 }));
}


TEST_CASE("request_move rejects a move for a piece currently on cooldown") {
    Board board(3, 1);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R, 1000 });
    GameEngine engine(std::move(board));

    CHECK_FALSE(engine.request_move(Position{ 0, 0 }, Position{ 2, 0 }));
    CHECK(board_of(engine) == "wR . .\n");
}

TEST_CASE("request_move still succeeds for a piece not on cooldown") {
    Board board(3, 1);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R });
    GameEngine engine(std::move(board));

    CHECK(engine.request_move(Position{ 0, 0 }, Position{ 2, 0 }));
}


TEST_CASE("request_jump rejects a jump for a piece currently on cooldown") {
    Board board(1, 1);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R, 1000 });
    GameEngine engine(std::move(board));

    CHECK_FALSE(engine.request_jump(Position{ 0, 0 }));
}

TEST_CASE("request_jump still succeeds for a piece not on cooldown") {
    Board board(1, 1);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R });
    GameEngine engine(std::move(board));

    CHECK(engine.request_jump(Position{ 0, 0 }));
}


TEST_CASE("a piece is on cooldown immediately after its move settles") {
    GameEngine engine(Parser::parse_board({ "wR . ." }));
    REQUIRE(engine.request_move(Position{ 0, 0 }, Position{ 2, 0 }));
    engine.wait(2 * GameEngine::kDefaultMoveMsPerCell);

    CHECK_FALSE(engine.is_selectable(Position{ 2, 0 }));
    CHECK_FALSE(engine.request_move(Position{ 2, 0 }, Position{ 1, 0 }));
}

TEST_CASE("a piece is selectable and movable again once its post-move cooldown elapses") {
    GameEngine engine(Parser::parse_board({ "wR . ." }));
    REQUIRE(engine.request_move(Position{ 0, 0 }, Position{ 2, 0 }));
    engine.wait(2 * GameEngine::kDefaultMoveMsPerCell);

    engine.wait(GameEngine::kCooldownMs);
    CHECK(engine.is_selectable(Position{ 2, 0 }));
    CHECK(engine.request_move(Position{ 2, 0 }, Position{ 1, 0 }));
}


TEST_CASE("a jump-landed piece is not put on cooldown") {
    GameEngine engine(Parser::parse_board({ "wR . ." }));
    REQUIRE(engine.request_jump(Position{ 0, 0 }));
    engine.wait(GameEngine::kJumpDurationMs);

    CHECK(engine.is_selectable(Position{ 0, 0 }));
    CHECK(engine.request_move(Position{ 0, 0 }, Position{ 2, 0 }));
}

}
