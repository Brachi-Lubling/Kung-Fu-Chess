#include "ThirdParty/doctest.h"

#include <sstream>
#include <string>

#include "protocol/ClientCommand.h"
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

} // namespace

TEST_SUITE("ClientCommand::apply") {

TEST_CASE("a click line selects the clicked cell") {
    Controller controller(make_board());

    ClientCommand::apply(controller, "click 0 0", Color::b); // (0,0) = bR

    REQUIRE(controller.has_selection(Color::b));
    CHECK(controller.selected(Color::b)->x == 0);
    CHECK(controller.selected(Color::b)->y == 0);
}

TEST_CASE("a jump line is applied to the controller") {
    Controller controller(make_board());
    ClientCommand::apply(controller, "click 0 0", Color::b);
    REQUIRE(controller.has_selection(Color::b));

    ClientCommand::apply(controller, "jump 0 0", Color::b);

    CHECK_FALSE(controller.has_selection(Color::b));
}

TEST_CASE("a deselect line cancels the active selection") {
    Controller controller(make_board());
    ClientCommand::apply(controller, "click 0 0", Color::b);
    REQUIRE(controller.has_selection(Color::b));

    ClientCommand::apply(controller, "deselect", Color::b);

    CHECK_FALSE(controller.has_selection(Color::b));
}

TEST_CASE("a wait line is ignored") {
    Controller controller(make_board());
    ClientCommand::apply(controller, "click 0 0", Color::b); // select bR at (0,0)
    ClientCommand::apply(controller, "click 0 1", Color::b); // schedule move to (0,1)

    ClientCommand::apply(controller, "wait " + std::to_string(GameEngine::kDefaultMoveMsPerCell), Color::b);

    CHECK(board_of(controller) == Parser::board_to_string(make_board()) + "\n");
}

TEST_CASE("a print line is ignored") {
    Controller controller(make_board());

    ClientCommand::apply(controller, "print board", Color::w);

    CHECK_FALSE(controller.has_selection(Color::w));
    CHECK(board_of(controller) == Parser::board_to_string(make_board()) + "\n");
}

TEST_CASE("malformed input is ignored without throwing") {
    Controller controller(make_board());

    SUBCASE("wrong arg count") {
        ClientCommand::apply(controller, "click 5", Color::w);
    }
    SUBCASE("non-numeric args") {
        ClientCommand::apply(controller, "click a b", Color::w);
    }
    SUBCASE("unknown command") {
        ClientCommand::apply(controller, "foo 1 2", Color::w);
    }
    SUBCASE("blank line") {
        ClientCommand::apply(controller, "", Color::w);
    }
    SUBCASE("a cell outside the board") {
        ClientCommand::apply(controller, "click 9999 9999", Color::w);
    }

    CHECK_FALSE(controller.has_selection(Color::w));
}

// ---- acting color scopes the command (see ControllerTests for the underlying selection behavior) ----

TEST_CASE("a click line applies to the passed acting color, independent of any other color's state") {
    Controller controller(make_board());

    ClientCommand::apply(controller, "click 0 0", Color::b); // (0,0) = bR

    CHECK(controller.has_selection(Color::b));
    CHECK_FALSE(controller.has_selection(Color::w));
}

TEST_CASE("a click line for a color that doesn't own the clicked piece is silently dropped") {
    Controller controller(make_board());

    ClientCommand::apply(controller, "click 0 0", Color::w); // (0,0) = bR; not white's piece

    CHECK_FALSE(controller.has_selection(Color::w));
}

}
