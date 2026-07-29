#include "ThirdParty/doctest.h"

#include "lobby/LobbyCommand.h"

TEST_SUITE("LobbyCommand") {

TEST_CASE("play carries no room code") {
    LobbyCommand cmd = LobbyCommand::play();

    CHECK(cmd.kind() == LobbyCommand::Kind::play);
    CHECK(cmd.room_code() == std::nullopt);
}

TEST_CASE("watch carries its room code") {
    LobbyCommand cmd = LobbyCommand::watch("AB234C");

    CHECK(cmd.kind() == LobbyCommand::Kind::watch);
    CHECK(cmd.room_code() == "AB234C");
}

TEST_CASE("watch normalizes a lowercase room code to uppercase") {
    LobbyCommand cmd = LobbyCommand::watch("ab234c");

    CHECK(cmd.room_code() == "AB234C");
}

TEST_CASE("resume carries its room code") {
    LobbyCommand cmd = LobbyCommand::resume("AB234C");

    CHECK(cmd.kind() == LobbyCommand::Kind::resume);
    CHECK(cmd.room_code() == "AB234C");
}

TEST_CASE("resume normalizes a lowercase room code to uppercase") {
    LobbyCommand cmd = LobbyCommand::resume("ab234c");

    CHECK(cmd.room_code() == "AB234C");
}

TEST_CASE("commands of the same kind are equal") {
    CHECK(LobbyCommand::play() == LobbyCommand::play());
    CHECK(LobbyCommand::watch("AB234C") == LobbyCommand::watch("AB234C"));
    CHECK(LobbyCommand::resume("AB234C") == LobbyCommand::resume("AB234C"));
}

TEST_CASE("commands differing in kind are not equal") {
    CHECK_FALSE(LobbyCommand::play() == LobbyCommand::watch("AB234C"));
    CHECK_FALSE(LobbyCommand::watch("AB234C") == LobbyCommand::resume("AB234C"));
}

TEST_CASE("commands differing in room code are not equal") {
    CHECK_FALSE(LobbyCommand::watch("AB234C") == LobbyCommand::watch("XY987Z"));
    CHECK_FALSE(LobbyCommand::resume("AB234C") == LobbyCommand::resume("XY987Z"));
}


TEST_CASE("to_line encodes play/watch/resume") {
    CHECK(LobbyCommand::play().to_line() == "play");
    CHECK(LobbyCommand::watch("AB234C").to_line() == "watch AB234C");
    CHECK(LobbyCommand::resume("AB234C").to_line() == "resume AB234C");
}

TEST_CASE("from_line is the inverse of to_line for every kind") {
    CHECK(LobbyCommand::from_line("play") == LobbyCommand::play());
    CHECK(LobbyCommand::from_line("watch AB234C") == LobbyCommand::watch("AB234C"));
    CHECK(LobbyCommand::from_line("resume AB234C") == LobbyCommand::resume("AB234C"));
}

TEST_CASE("from_line normalizes a lowercase wire room code") {
    CHECK(LobbyCommand::from_line("watch ab234c") == LobbyCommand::watch("AB234C"));
    CHECK(LobbyCommand::from_line("resume ab234c") == LobbyCommand::resume("AB234C"));
}

TEST_CASE("from_line rejects malformed or unknown input without throwing") {
    SUBCASE("extra token on play") {
        CHECK_FALSE(LobbyCommand::from_line("play extra").has_value());
    }
    SUBCASE("missing room code") {
        CHECK_FALSE(LobbyCommand::from_line("watch").has_value());
    }
    SUBCASE("extra token on watch") {
        CHECK_FALSE(LobbyCommand::from_line("watch AB234C extra").has_value());
    }
    SUBCASE("missing room code on resume") {
        CHECK_FALSE(LobbyCommand::from_line("resume").has_value());
    }
    SUBCASE("extra token on resume") {
        CHECK_FALSE(LobbyCommand::from_line("resume AB234C extra").has_value());
    }
    SUBCASE("unknown command") {
        CHECK_FALSE(LobbyCommand::from_line("foo AB234C").has_value());
    }
    SUBCASE("blank line") {
        CHECK_FALSE(LobbyCommand::from_line("").has_value());
    }
}

}
