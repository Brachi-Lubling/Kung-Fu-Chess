#include "ThirdParty/doctest.h"

#include "Command.h"

TEST_SUITE("Command") {

TEST_CASE("click carries its cell") {
    Command cmd = Command::click(Position{ 3, 4 });

    CHECK(cmd.kind() == Command::Kind::click);
    REQUIRE(cmd.cell().has_value());
    CHECK(cmd.cell()->x == 3);
    CHECK(cmd.cell()->y == 4);
}

TEST_CASE("jump carries its cell") {
    Command cmd = Command::jump(Position{ 1, 2 });

    CHECK(cmd.kind() == Command::Kind::jump);
    REQUIRE(cmd.cell().has_value());
    CHECK(cmd.cell()->x == 1);
    CHECK(cmd.cell()->y == 2);
}

TEST_CASE("deselect carries no cell") {
    Command cmd = Command::deselect();

    CHECK(cmd.kind() == Command::Kind::deselect);
    CHECK_FALSE(cmd.cell().has_value());
}

TEST_CASE("commands of the same kind and cell are equal") {
    CHECK(Command::click(Position{ 2, 2 }) == Command::click(Position{ 2, 2 }));
    CHECK(Command::deselect() == Command::deselect());
}

TEST_CASE("commands differing in kind or cell are not equal") {
    CHECK_FALSE(Command::click(Position{ 2, 2 }) == Command::jump(Position{ 2, 2 }));
    CHECK_FALSE(Command::click(Position{ 2, 2 }) == Command::click(Position{ 3, 2 }));
    CHECK_FALSE(Command::click(Position{ 2, 2 }) == Command::deselect());
}

}
