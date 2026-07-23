#include "ThirdParty/doctest.h"

#include "Command.h"
#include "Controller.h"
#include "GameGateway.h"
#include "LocalGameGateway.h"
#include "Parser.h"

namespace {

Board make_board() {
    return Parser::parse_board({
        "bR bN .",
        ".  .  .",
        "wR .  wN",
    });
}

} // namespace

TEST_SUITE("LocalGameGateway::send") {

TEST_CASE("a click command selects the clicked cell") {
    Controller controller(make_board());
    LocalGameGateway local_gateway(controller);
    GameGateway& gateway = local_gateway;

    gateway.send(Command::click(0, 0));

    REQUIRE(controller.has_selection());
    CHECK(controller.selected()->x == 0);
    CHECK(controller.selected()->y == 0);
}

TEST_CASE("a click then a jump command dispatches to jump and clears the selection") {
    Controller controller(make_board());
    LocalGameGateway local_gateway(controller);
    GameGateway& gateway = local_gateway;
    gateway.send(Command::click(0, 0));
    REQUIRE(controller.has_selection());

    gateway.send(Command::jump(0, 0));

    CHECK_FALSE(controller.has_selection());
}

TEST_CASE("a click then a deselect command cancels the active selection") {
    Controller controller(make_board());
    LocalGameGateway local_gateway(controller);
    GameGateway& gateway = local_gateway;
    gateway.send(Command::click(0, 0));
    REQUIRE(controller.has_selection());

    gateway.send(Command::deselect());

    CHECK_FALSE(controller.has_selection());
}

TEST_CASE("an out-of-board click is ignored without throwing and leaves no selection") {
    Controller controller(make_board());
    LocalGameGateway local_gateway(controller);
    GameGateway& gateway = local_gateway;

    gateway.send(Command::click(9999, 9999));

    CHECK_FALSE(controller.has_selection());
}

}
