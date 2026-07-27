#include "ThirdParty/doctest.h"

#include <sstream>
#include <stdexcept>

#include "engine/Controller.h"
#include "engine/GameEngine.h"
#include "protocol/Parser.h"

namespace {

Board make_board() {
    return Parser::parse_board({
        "bR bN .",
        ".  .  .",
        "wR .  wN",
    });
}

std::string board_of(const Controller& controller) {
    std::ostringstream oss;
    controller.print(oss);
    return oss.str();
}

}

TEST_SUITE("Controller") {


TEST_CASE("clicking a cell outside the board throws") {
    SUBCASE("negative coordinate") {
        Controller controller(make_board());
        CHECK_THROWS_AS(controller.click(Position{ -1, 0 }, Color::w), std::out_of_range);
    }
    SUBCASE("past the board's far edge") {
        Controller controller(make_board());
        CHECK_THROWS_AS(controller.click(Position{ 3, 0 }, Color::w), std::out_of_range);
    }
    SUBCASE("degenerate 0x0 board") {
        Controller controller(Parser::parse_board({}));
        CHECK_THROWS_AS(controller.click(Position{ 0, 0 }, Color::w), std::out_of_range);
    }
}


TEST_CASE("deselect cancels an active selection") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    REQUIRE(controller.has_selection(Color::b));

    controller.deselect(Color::b);
    CHECK_FALSE(controller.has_selection(Color::b));
}

TEST_CASE("deselect when nothing is selected is a no-op") {
    Controller controller(make_board());
    controller.deselect(Color::w);
    CHECK_FALSE(controller.has_selection(Color::w));
}


TEST_CASE("clicking an empty cell with no selection is ignored") {
    Controller controller(make_board());
    controller.click(Position{ 2, 0 }, Color::w);
    controller.click(Position{ 1, 1 }, Color::w);
    CHECK_FALSE(controller.has_selection(Color::w));
}

TEST_CASE("clicking a piece with no selection selects it") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    REQUIRE(controller.has_selection(Color::b));
    CHECK(controller.selected(Color::b)->x == 0);
    CHECK(controller.selected(Color::b)->y == 0);
}


TEST_CASE("clicking another friendly piece replaces the selection") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 1, 0 }, Color::b);
    REQUIRE(controller.has_selection(Color::b));
    CHECK(controller.selected(Color::b)->x == 1);
    CHECK(controller.selected(Color::b)->y == 0);
    CHECK(board_of(controller) == Parser::board_to_string(make_board()) + "\n");
}

TEST_CASE("re-clicking the same selected piece keeps it selected") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 0 }, Color::b);
    REQUIRE(controller.has_selection(Color::b));
    CHECK(controller.selected(Color::b)->x == 0);
    CHECK(controller.selected(Color::b)->y == 0);
}


TEST_CASE("clicking an empty cell while a piece is selected eventually moves it there") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 1 }, Color::b);

    CHECK_FALSE(controller.has_selection(Color::b));
    controller.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(controller) == ". bN .\nbR . .\nwR . wN\n");
}

TEST_CASE("clicking an enemy piece while a piece is selected eventually captures it") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 2 }, Color::b);

    CHECK_FALSE(controller.has_selection(Color::b));
    controller.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(controller) == ". bN .\n. . .\nbR . wN\n");
}

TEST_CASE("the vacated source cell is empty once the move has arrived") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 1 }, Color::b);
    controller.wait(GameEngine::kDefaultMoveMsPerCell);

    controller.click(Position{ 0, 0 }, Color::b);
    CHECK_FALSE(controller.has_selection(Color::b));
}

TEST_CASE("a cell with a move in flight cannot be reselected") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 1 }, Color::b);

    controller.click(Position{ 0, 0 }, Color::b);
    CHECK_FALSE(controller.has_selection(Color::b));
}

TEST_CASE("consecutive moves chain correctly once each one arrives") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 1 }, Color::b);
    controller.wait(GameEngine::kDefaultMoveMsPerCell);
    controller.wait(GameEngine::kCooldownMs);

    controller.click(Position{ 0, 1 }, Color::b);
    REQUIRE(controller.has_selection(Color::b));
    CHECK(controller.selected(Color::b)->x == 0);
    CHECK(controller.selected(Color::b)->y == 1);

    controller.click(Position{ 0, 2 }, Color::b);
    controller.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK_FALSE(controller.has_selection(Color::b));
    CHECK(board_of(controller) == ". bN .\n. . .\nbR . wN\n");
}


TEST_CASE("the board still shows the piece at its original cell before arrival") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 1 }, Color::b);

    controller.wait(GameEngine::kDefaultMoveMsPerCell - 1);
    CHECK(board_of(controller) == Parser::board_to_string(make_board()) + "\n");
}

TEST_CASE("the piece appears at the destination once enough time has passed") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 1 }, Color::b);

    controller.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(controller) == ". bN .\nbR . .\nwR . wN\n");
}


TEST_CASE("a piece already moving cannot be redirected to a new destination") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 1 }, Color::b);

    controller.click(Position{ 0, 0 }, Color::b);
    CHECK_FALSE(controller.has_selection(Color::b));

    controller.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(controller) == ". bN .\nbR . .\nwR . wN\n");
}

TEST_CASE("a piece can be selected and moved again once its post-move cooldown elapses") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 1 }, Color::b);
    controller.wait(GameEngine::kDefaultMoveMsPerCell);
    controller.wait(GameEngine::kCooldownMs);

    controller.click(Position{ 0, 1 }, Color::b);
    REQUIRE(controller.has_selection(Color::b));
    CHECK(controller.selected(Color::b)->x == 0);
    CHECK(controller.selected(Color::b)->y == 1);

    controller.click(Position{ 0, 2 }, Color::b);
    CHECK_FALSE(controller.has_selection(Color::b));
    controller.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(controller) == ". bN .\n. . .\nbR . wN\n");
}


TEST_CASE("a snapshot taken with no selection has selected == nullopt") {
    Controller controller(make_board());
    CHECK(controller.snapshot().selected_b == std::nullopt);
}

TEST_CASE("a snapshot taken with an active selection reports the selected cell") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    REQUIRE(controller.has_selection(Color::b));

    CHECK(controller.snapshot().selected_b == Position{ 0, 0 });
}

TEST_CASE("a snapshot taken after the selection is cancelled reports nullopt again") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 1, 1 }, Color::b);
    REQUIRE_FALSE(controller.has_selection(Color::b));

    CHECK(controller.snapshot().selected_b == std::nullopt);
}


TEST_CASE("a move that doesn't match the selected piece's shape cancels the selection") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 1, 1 }, Color::b);

    CHECK_FALSE(controller.has_selection(Color::b));
    CHECK(board_of(controller) == Parser::board_to_string(make_board()) + "\n");
}

TEST_CASE("a blocked straight move cancels the selection") {
    Controller controller(Parser::parse_board({
        "bR .",
        "bN .",
        ".  .",
    }));
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 2 }, Color::b);

    CHECK_FALSE(controller.has_selection(Color::b));
}


TEST_CASE("when two pieces attempt to swap places along the same route, whichever moved first wins") {
    SUBCASE("white moves first") {
        Controller controller(Parser::parse_board({ "wR . . bR" }));
        controller.click(Position{ 0, 0 }, Color::w);
        controller.click(Position{ 3, 0 }, Color::w);
        controller.click(Position{ 3, 0 }, Color::b);
        controller.click(Position{ 0, 0 }, Color::b);

        controller.wait(3 * GameEngine::kDefaultMoveMsPerCell);
        CHECK(board_of(controller) == ". wR . .\n");
    }

    SUBCASE("black moves first") {
        Controller controller(Parser::parse_board({ "wR . . bR" }));
        controller.click(Position{ 3, 0 }, Color::b);
        controller.click(Position{ 0, 0 }, Color::b);
        controller.click(Position{ 0, 0 }, Color::w);
        controller.click(Position{ 3, 0 }, Color::w);

        controller.wait(3 * GameEngine::kDefaultMoveMsPerCell);
        CHECK(board_of(controller) == ". . bR .\n");
    }
}

TEST_CASE("a move that collides with another in-flight move's route is still scheduled, clearing the selection") {
    Controller controller(Parser::parse_board({ "wR . . bR" }));
    controller.click(Position{ 0, 0 }, Color::w);
    controller.click(Position{ 3, 0 }, Color::w);
    controller.click(Position{ 3, 0 }, Color::b);
    controller.click(Position{ 0, 0 }, Color::b);

    CHECK_FALSE(controller.has_selection(Color::b));
    CHECK(board_of(controller) == "wR . . bR\n");

    controller.wait(3 * GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(controller) == ". wR . .\n");
}

TEST_CASE("a move onto another route's cell is rejected for its own illegality, not treated as a collision") {
    Controller controller(Parser::parse_board({
        ".  .  .  .",
        "wQ .  .  bK",
        ".  .  bP .",
        ".  .  .  .",
    }));
    controller.click(Position{ 0, 1 }, Color::w);
    controller.click(Position{ 3, 1 }, Color::w);
    controller.wait(200);

    controller.click(Position{ 2, 2 }, Color::b);
    controller.click(Position{ 2, 1 }, Color::b);

    controller.wait(3000);
    CHECK(board_of(controller) == ". . . .\n. . . wQ\n. . bP .\n. . . .\n");
}


TEST_CASE("a knight cannot land on a friendly piece, even though the move shape is legal") {
    Controller controller(Parser::parse_board({
        ".  wP .",
        ".  .  .",
        "wN .  .",
    }));
    controller.click(Position{ 0, 2 }, Color::w);
    controller.click(Position{ 1, 0 }, Color::w);

    controller.wait(GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(controller) == ". wP .\n. . .\nwN . .\n");
}


TEST_CASE("a click on an unrelated empty cell after a failed redirect schedules nothing") {
    Controller controller(Parser::parse_board({ "wR . ." }));
    controller.click(Position{ 0, 0 }, Color::w);
    controller.click(Position{ 1, 0 }, Color::w);
    controller.click(Position{ 0, 0 }, Color::w);
    controller.click(Position{ 2, 0 }, Color::w);

    controller.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    CHECK(board_of(controller) == ". wR .\n");
}


TEST_CASE("selecting then jumping the same piece clears the selection") {
    Controller controller(Parser::parse_board({ "wR . ." }));
    controller.click(Position{ 0, 0 }, Color::w);
    REQUIRE(controller.has_selection(Color::w));

    controller.jump(Position{ 0, 0 }, Color::w);
    CHECK_FALSE(controller.has_selection(Color::w));

    controller.click(Position{ 2, 0 }, Color::w);
    controller.wait(GameEngine::kJumpDurationMs);
    CHECK(board_of(controller) == "wR . .\n");
}


TEST_CASE("once the game is over, further clicks are ignored") {
    Controller controller(Parser::parse_board({ "wR . bK", "wN . ." }));
    controller.click(Position{ 0, 0 }, Color::w);
    controller.click(Position{ 2, 0 }, Color::w);
    controller.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    REQUIRE(controller.game_over());

    controller.click(Position{ 0, 1 }, Color::w);
    CHECK_FALSE(controller.has_selection(Color::w));
    CHECK(board_of(controller) == ". . wR\nwN . .\n");
}

TEST_CASE("once the game is over, deselect still clears any stale selection") {
    Controller controller(Parser::parse_board({ "wR . bK", "wN . ." }));
    controller.click(Position{ 0, 0 }, Color::w);
    controller.click(Position{ 2, 0 }, Color::w);
    controller.wait(2 * GameEngine::kDefaultMoveMsPerCell);
    REQUIRE(controller.game_over());

    controller.click(Position{ 0, 1 }, Color::w);
    controller.deselect(Color::w);
    CHECK_FALSE(controller.has_selection(Color::w));
}


TEST_CASE("clicking an enemy piece with no selection of your own does not select it") {
    Controller controller(make_board());
    controller.click(Position{ 0, 0 }, Color::w);
    CHECK_FALSE(controller.has_selection(Color::w));
}

TEST_CASE("white and black can each hold an independent selection at once") {
    Controller controller(make_board());
    controller.click(Position{ 0, 2 }, Color::w);
    controller.click(Position{ 0, 0 }, Color::b);

    CHECK(controller.selected(Color::w) == Position{ 0, 2 });
    CHECK(controller.selected(Color::b) == Position{ 0, 0 });
}

TEST_CASE("black selecting and moving their own piece does not disturb white's unrelated pending selection") {
    Controller controller(make_board());
    controller.click(Position{ 0, 2 }, Color::w);
    controller.click(Position{ 0, 0 }, Color::b);
    controller.click(Position{ 0, 1 }, Color::b);

    CHECK_FALSE(controller.has_selection(Color::b));
    CHECK(controller.has_selection(Color::w));
    CHECK(controller.selected(Color::w) == Position{ 0, 2 });
}

TEST_CASE("deselect clears only the acting color's own selection") {
    Controller controller(make_board());
    controller.click(Position{ 0, 2 }, Color::w);
    controller.click(Position{ 0, 0 }, Color::b);

    controller.deselect(Color::w);
    CHECK_FALSE(controller.has_selection(Color::w));
    CHECK(controller.has_selection(Color::b));
}


TEST_CASE("forfeit ends the game and records white as the winner") {
    Controller controller(make_board());
    controller.forfeit(Color::w);

    CHECK(controller.game_over());
    CHECK(controller.snapshot().winner == Color::w);
}

TEST_CASE("forfeit ends the game and records black as the winner") {
    Controller controller(make_board());
    controller.forfeit(Color::b);

    CHECK(controller.game_over());
    CHECK(controller.snapshot().winner == Color::b);
}

}
