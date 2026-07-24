#include "ThirdParty/doctest.h"

#include "protocol/Command.h"

TEST_SUITE("Command") {

TEST_CASE("click carries its cell") {
    Command cmd = Command::click(3, 4);

    CHECK(cmd.kind() == Command::Kind::click);
    REQUIRE(cmd.cell().has_value());
    CHECK(cmd.cell()->x == 3);
    CHECK(cmd.cell()->y == 4);
}

TEST_CASE("jump carries its cell") {
    Command cmd = Command::jump(1, 2);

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
    CHECK(Command::click(2, 2) == Command::click(2, 2));
    CHECK(Command::deselect() == Command::deselect());
}

TEST_CASE("commands differing in kind or cell are not equal") {
    CHECK_FALSE(Command::click(2, 2) == Command::jump(2, 2));
    CHECK_FALSE(Command::click(2, 2) == Command::click(3, 2));
    CHECK_FALSE(Command::click(2, 2) == Command::deselect());
}

// ---- wire encoding ----------------------------------------------------------

TEST_CASE("to_line encodes click/jump/deselect") {
    CHECK(Command::click(3, 4).to_line() == "click 3 4");
    CHECK(Command::jump(1, 2).to_line() == "jump 1 2");
    CHECK(Command::deselect().to_line() == "deselect");
}

TEST_CASE("from_line is the inverse of to_line for every kind") {
    CHECK(Command::from_line("click 3 4") == Command::click(3, 4));
    CHECK(Command::from_line("jump 1 2") == Command::jump(1, 2));
    CHECK(Command::from_line("deselect") == Command::deselect());
}

TEST_CASE("from_line rejects malformed or unknown input without throwing") {
    SUBCASE("wrong arg count") {
        CHECK_FALSE(Command::from_line("click 5").has_value());
    }
    SUBCASE("non-numeric args") {
        CHECK_FALSE(Command::from_line("click a b").has_value());
    }
    SUBCASE("unknown command") {
        CHECK_FALSE(Command::from_line("foo 1 2").has_value());
    }
    SUBCASE("blank line") {
        CHECK_FALSE(Command::from_line("").has_value());
    }
    SUBCASE("deselect with trailing tokens") {
        CHECK_FALSE(Command::from_line("deselect 1").has_value());
    }
}

}
