#include "ThirdParty/doctest.h"

#include "Constants.h"
#include "protocol/Parser.h"
#include "engine/RealTimeArbiter.h"

TEST_SUITE("RealTimeArbiter::advance") {


TEST_CASE("a head-on swap resolves in favor of whichever side was scheduled first") {
    SUBCASE("white scheduled first: wR wins, truncated to (1,0)") {
        Board board = Parser::parse_board({ "wR . . bR" });
        RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
        arbiter.schedule_move(Position{ 0, 0 }, Position{ 3, 0 }, *board.get_at(0, 0));
        arbiter.schedule_move(Position{ 3, 0 }, Position{ 0, 0 }, *board.get_at(3, 0));

        CHECK_FALSE(arbiter.advance(2 * constants::kDefaultMoveMsPerCell));
        CHECK(Parser::board_to_string(board) == ". wR . .");
        CHECK(board.get_at(1, 0)->cooldown_end_ms == arbiter.clock_ms() + constants::kCooldownMs);
    }

    SUBCASE("black scheduled first: bR wins, truncated to (2,0)") {
        Board board = Parser::parse_board({ "wR . . bR" });
        RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
        arbiter.schedule_move(Position{ 3, 0 }, Position{ 0, 0 }, *board.get_at(3, 0));
        arbiter.schedule_move(Position{ 0, 0 }, Position{ 3, 0 }, *board.get_at(0, 0));

        CHECK_FALSE(arbiter.advance(2 * constants::kDefaultMoveMsPerCell));
        CHECK(Parser::board_to_string(board) == ". . bR .");
        CHECK(board.get_at(2, 0)->cooldown_end_ms == arbiter.clock_ms() + constants::kCooldownMs);
    }
}

TEST_CASE("a head-on swap is untouched until the collision instant is actually due") {
    Board board = Parser::parse_board({ "wR . . bR" });
    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 3, 0 }, *board.get_at(0, 0));
    arbiter.schedule_move(Position{ 3, 0 }, Position{ 0, 0 }, *board.get_at(3, 0));

    arbiter.advance(2 * constants::kDefaultMoveMsPerCell - 1);
    CHECK(arbiter.is_moving(0, 0));
    CHECK(arbiter.is_moving(3, 0));
    CHECK(Parser::board_to_string(board) == "wR . . bR");
}


TEST_CASE("resolving one collision can expose a second, and both resolve in one advance() call") {
    Board board(4, 2);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R });
    board.place_at(3, 0, Cell{ Color::b, PieceType::R });
    board.place_at(1, 1, Cell{ Color::b, PieceType::B });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 3, 0 }, *board.get_at(0, 0));
    arbiter.schedule_move(Position{ 3, 0 }, Position{ 0, 0 }, *board.get_at(3, 0));
    arbiter.schedule_move(Position{ 1, 1 }, Position{ 1, 0 }, *board.get_at(1, 1));

    CHECK_FALSE(arbiter.advance(2 * constants::kDefaultMoveMsPerCell));
    CHECK(Parser::board_to_string(board) == ". wR . .\n. . . .");
}


TEST_CASE("crossing diagonal paths collide at their single shared cell") {
    Board board(5, 5);
    board.place_at(0, 0, Cell{ Color::w, PieceType::B });
    board.place_at(4, 0, Cell{ Color::b, PieceType::B });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 4, 4 }, *board.get_at(0, 0));
    arbiter.schedule_move(Position{ 4, 0 }, Position{ 0, 4 }, *board.get_at(4, 0));

    CHECK_FALSE(arbiter.advance(2 * constants::kDefaultMoveMsPerCell));
    CHECK(Parser::board_to_string(board) ==
          ". . . . .\n. . . . .\n. . wB . .\n. . . . .\n. . . . .");
}


TEST_CASE("two pending moves whose paths share no cell settle normally") {
    Board board = Parser::parse_board({
        ".  . .",
        ".  . .",
        "wR . bR",
    });
    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 2 }, Position{ 0, 0 }, *board.get_at(0, 2));
    arbiter.schedule_move(Position{ 2, 2 }, Position{ 2, 0 }, *board.get_at(2, 2));

    CHECK_FALSE(arbiter.advance(2 * constants::kDefaultMoveMsPerCell));
    CHECK(Parser::board_to_string(board) == "wR . bR\n. . .\n. . .");
}


TEST_CASE("a knight completes its own route untouched, regardless of scheduling order") {
    auto run_case = [](bool knight_scheduled_first) {
        Board board(3, 5);
        board.place_at(0, 0, Cell{ Color::w, PieceType::N });
        board.place_at(2, 4, Cell{ Color::b, PieceType::R });

        RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
        if (knight_scheduled_first) {
            arbiter.schedule_move(Position{ 0, 0 }, Position{ 2, 1 }, *board.get_at(0, 0));
            arbiter.schedule_move(Position{ 2, 4 }, Position{ 2, 1 }, *board.get_at(2, 4));
        } else {
            arbiter.schedule_move(Position{ 2, 4 }, Position{ 2, 1 }, *board.get_at(2, 4));
            arbiter.schedule_move(Position{ 0, 0 }, Position{ 2, 1 }, *board.get_at(0, 0));
        }

        arbiter.advance(2 * constants::kDefaultMoveMsPerCell);
        CHECK(board.get_at(2, 1)->type == PieceType::N);
        CHECK_FALSE(board.get_at(0, 0).has_value());

        arbiter.advance(constants::kDefaultMoveMsPerCell);
        CHECK(board.get_at(2, 1)->type == PieceType::R);
        CHECK_FALSE(board.get_at(2, 4).has_value());
    };

    SUBCASE("knight scheduled first") {
        run_case(true);
    }
    SUBCASE("knight scheduled second") {
        run_case(false);
    }
}


TEST_CASE("a plain arrival capture of a static enemy king reports a king capture") {
    Board board = Parser::parse_board({ "wR bK . ." });
    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 1, 0 }, *board.get_at(0, 0));

    CHECK(arbiter.advance(constants::kDefaultMoveMsPerCell));
    CHECK(Parser::board_to_string(board) == ". wR . .");
}

TEST_CASE("a King removed as a collision loser reports a king capture, same as a normal capture") {
    Board board = Parser::parse_board({ "wR . . bK" });
    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 3, 0 }, *board.get_at(0, 0));
    arbiter.schedule_move(Position{ 3, 0 }, Position{ 0, 0 }, *board.get_at(3, 0));

    CHECK(arbiter.advance(2 * constants::kDefaultMoveMsPerCell));
    CHECK(Parser::board_to_string(board) == ". wR . .");
}


TEST_CASE("a later-scheduled friendly rook truncates one cell short of an earlier friendly rook's landing") {
    Board board(6, 1);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R });
    board.place_at(5, 0, Cell{ Color::w, PieceType::R });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 2, 0 }, *board.get_at(0, 0));
    arbiter.schedule_move(Position{ 5, 0 }, Position{ 2, 0 }, *board.get_at(5, 0));

    CHECK_FALSE(arbiter.advance(3 * constants::kDefaultMoveMsPerCell));
    CHECK(Parser::board_to_string(board) == ". . wR wR . .");
}

TEST_CASE("crossing diagonal paths, same color: the higher-sequence bishop stops one cell short") {
    Board board(5, 5);
    board.place_at(0, 0, Cell{ Color::w, PieceType::B });
    board.place_at(4, 0, Cell{ Color::w, PieceType::B });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 4, 4 }, *board.get_at(0, 0));
    arbiter.schedule_move(Position{ 4, 0 }, Position{ 0, 4 }, *board.get_at(4, 0));

    arbiter.advance(2 * constants::kDefaultMoveMsPerCell);
    CHECK(board.get_at(3, 1)->type == PieceType::B);
    CHECK_FALSE(board.get_at(4, 0).has_value());
    CHECK(board.get_at(0, 0).has_value());

    arbiter.advance(2 * constants::kDefaultMoveMsPerCell);
    CHECK(board.get_at(4, 4)->type == PieceType::B);
    CHECK_FALSE(board.get_at(0, 0).has_value());
}

TEST_CASE("a friendly collision is untouched until the collision instant is actually due") {
    Board board(5, 5);
    board.place_at(0, 0, Cell{ Color::w, PieceType::B });
    board.place_at(4, 0, Cell{ Color::w, PieceType::B });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 4, 4 }, *board.get_at(0, 0));
    arbiter.schedule_move(Position{ 4, 0 }, Position{ 0, 4 }, *board.get_at(4, 0));

    arbiter.advance(2 * constants::kDefaultMoveMsPerCell - 1);
    CHECK(arbiter.is_moving(0, 0));
    CHECK(arbiter.is_moving(4, 0));
    CHECK(Parser::board_to_string(board) ==
          "wB . . . wB\n. . . . .\n. . . . .\n. . . . .\n. . . . .");
}

TEST_CASE("two friendly pending moves whose paths share no cell settle normally") {
    Board board = Parser::parse_board({
        ".  . .",
        ".  . .",
        "wR . wR",
    });
    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 2 }, Position{ 0, 0 }, *board.get_at(0, 2));
    arbiter.schedule_move(Position{ 2, 2 }, Position{ 2, 0 }, *board.get_at(2, 2));

    CHECK_FALSE(arbiter.advance(2 * constants::kDefaultMoveMsPerCell));
    CHECK(Parser::board_to_string(board) == "wR . wR\n. . .\n. . .");
}


TEST_CASE("a friendly knight still passes through a shared cell that isn't its own destination") {
    Board board(4, 2);
    board.place_at(2, 0, Cell{ Color::w, PieceType::N });
    board.place_at(1, 0, Cell{ Color::w, PieceType::R });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 2, 0 }, Position{ 0, 1 }, *board.get_at(2, 0));
    arbiter.schedule_move(Position{ 1, 0 }, Position{ 3, 0 }, *board.get_at(1, 0));

    arbiter.advance(2 * constants::kDefaultMoveMsPerCell);
    CHECK(board.get_at(0, 1)->type == PieceType::N);
    CHECK(board.get_at(3, 0)->type == PieceType::R);
    CHECK_FALSE(board.get_at(2, 0).has_value());
    CHECK_FALSE(board.get_at(1, 0).has_value());
}

TEST_CASE("a friendly piece yields rather than let a knight land on top of it, and vice versa") {
    Board board(3, 5);
    board.place_at(0, 0, Cell{ Color::w, PieceType::N });
    board.place_at(2, 4, Cell{ Color::w, PieceType::R });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 2, 1 }, *board.get_at(0, 0));
    arbiter.schedule_move(Position{ 2, 4 }, Position{ 2, 1 }, *board.get_at(2, 4));

    arbiter.advance(3 * constants::kDefaultMoveMsPerCell);
    CHECK(board.get_at(2, 1)->type == PieceType::N);
    CHECK(board.get_at(2, 2)->type == PieceType::R);
    CHECK_FALSE(board.get_at(0, 0).has_value());
    CHECK_FALSE(board.get_at(2, 4).has_value());
}


TEST_CASE("a friendly piece already adjacent to the shared cell yields as a no-op, not a truncated landing") {
    Board board(4, 2);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R });
    board.place_at(2, 1, Cell{ Color::w, PieceType::R });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 3, 0 }, *board.get_at(0, 0));
    arbiter.schedule_move(Position{ 2, 1 }, Position{ 2, 0 }, *board.get_at(2, 1));

    CHECK_FALSE(arbiter.advance(2 * constants::kDefaultMoveMsPerCell));
    CHECK_FALSE(arbiter.is_moving(2, 1));
    CHECK(board.get_at(2, 1)->cooldown_end_ms == 0);
    CHECK_FALSE(board.get_at(2, 0).has_value());
    CHECK(arbiter.is_moving(0, 0));
}

TEST_CASE("a friendly head-on overlap with two simultaneously-due shared cells still resolves deterministically") {
    Board board(4, 1);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R });
    board.place_at(3, 0, Cell{ Color::w, PieceType::R });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 2, 0 }, *board.get_at(0, 0));
    arbiter.schedule_move(Position{ 3, 0 }, Position{ 0, 0 }, *board.get_at(3, 0));

    CHECK_FALSE(arbiter.advance(2 * constants::kDefaultMoveMsPerCell));
    CHECK_FALSE(arbiter.is_moving(3, 0));
    CHECK(board.get_at(2, 0)->cooldown_end_ms == arbiter.clock_ms() + constants::kCooldownMs);
    CHECK(board.get_at(3, 0)->cooldown_end_ms == 0);
    CHECK(Parser::board_to_string(board) == ". . wR wR");
}

TEST_CASE("a normal (non-zero-length) friendly yield still gets cooldown-stamped on landing") {
    Board board(6, 1);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R });
    board.place_at(5, 0, Cell{ Color::w, PieceType::R });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 2, 0 }, *board.get_at(0, 0));
    arbiter.schedule_move(Position{ 5, 0 }, Position{ 2, 0 }, *board.get_at(5, 0));

    arbiter.advance(3 * constants::kDefaultMoveMsPerCell);
    CHECK(board.get_at(3, 0)->cooldown_end_ms == arbiter.clock_ms() + constants::kCooldownMs);
}


TEST_CASE("same-color blocker truncates one cell short") {
    Board board(5, 2);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R });
    board.place_at(2, 1, Cell{ Color::w, PieceType::R });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 2, 1 }, Position{ 2, 0 }, *board.get_at(2, 1));
    arbiter.advance(constants::kDefaultMoveMsPerCell);

    arbiter.schedule_move(Position{ 0, 0 }, Position{ 4, 0 }, *board.get_at(0, 0));
    arbiter.advance(2 * constants::kDefaultMoveMsPerCell);

    CHECK(Parser::board_to_string(board) == ". wR wR . .\n. . . . .");
}

TEST_CASE("enemy blocker not at the destination stops the mover, with no pass-through and no capture") {
    Board board(5, 2);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R });
    board.place_at(2, 1, Cell{ Color::b, PieceType::R });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 2, 1 }, Position{ 2, 0 }, *board.get_at(2, 1));
    arbiter.advance(constants::kDefaultMoveMsPerCell);

    arbiter.schedule_move(Position{ 0, 0 }, Position{ 4, 0 }, *board.get_at(0, 0));
    arbiter.advance(2 * constants::kDefaultMoveMsPerCell);

    CHECK(Parser::board_to_string(board) == ". wR bR . .\n. . . . .");
}

TEST_CASE("enemy at the final destination is unaffected, still resolves as a normal capture-on-arrival") {
    Board board(3, 2);
    board.place_at(0, 0, Cell{ Color::w, PieceType::R });
    board.place_at(2, 1, Cell{ Color::b, PieceType::R });

    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.schedule_move(Position{ 2, 1 }, Position{ 2, 0 }, *board.get_at(2, 1));
    arbiter.advance(constants::kDefaultMoveMsPerCell);

    arbiter.schedule_move(Position{ 0, 0 }, Position{ 2, 0 }, *board.get_at(0, 0));
    arbiter.advance(2 * constants::kDefaultMoveMsPerCell);

    CHECK_FALSE(board.get_at(0, 0).has_value());
    CHECK(board.get_at(2, 0)->type == PieceType::R);
    CHECK(board.get_at(2, 0)->color == Color::w);
}

}

TEST_SUITE("RealTimeArbiter::move_progress_at") {

TEST_CASE("a pending move reports its destination and scheduling/arrival clock times") {
    Board board = Parser::parse_board({ "wR . ." });
    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);
    arbiter.advance(500);
    arbiter.schedule_move(Position{ 0, 0 }, Position{ 2, 0 }, *board.get_at(0, 0));

    std::optional<RealTimeArbiter::MoveProgress> progress = arbiter.move_progress_at(0, 0);

    REQUIRE(progress.has_value());
    CHECK(progress->dest == Position{ 2, 0 });
    CHECK(progress->scheduled_ms == 500);
    CHECK(progress->arrival_ms == 500 + 2 * constants::kDefaultMoveMsPerCell);
}

TEST_CASE("a cell with no pending move has no move progress") {
    Board board = Parser::parse_board({ "wR . ." });
    RealTimeArbiter arbiter(board, constants::kDefaultMoveMsPerCell);

    CHECK_FALSE(arbiter.move_progress_at(0, 0).has_value());
}

}
