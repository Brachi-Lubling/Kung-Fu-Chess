#include "ThirdParty/doctest.h"

#include "lobby/LobbyReply.h"

TEST_SUITE("LobbyReply") {

TEST_CASE("searching carries no fields") {
    LobbyReply reply = LobbyReply::searching();

    CHECK(reply.kind() == LobbyReply::Kind::searching);
    CHECK(reply.room_code() == std::nullopt);
    CHECK(reply.color() == std::nullopt);
    CHECK(reply.white_occupied() == std::nullopt);
    CHECK(reply.black_occupied() == std::nullopt);
    CHECK(reply.reason() == std::nullopt);
}

TEST_CASE("matched carries its room_code and color") {
    LobbyReply reply = LobbyReply::matched("AB234C", Color::w);

    CHECK(reply.kind() == LobbyReply::Kind::matched);
    CHECK(reply.room_code() == "AB234C");
    CHECK(reply.color() == Color::w);
    CHECK(reply.white_occupied() == std::nullopt);
    CHECK(reply.black_occupied() == std::nullopt);
    CHECK(reply.reason() == std::nullopt);
}

TEST_CASE("watch_joined carries its room_code and occupied flags") {
    LobbyReply reply = LobbyReply::watch_joined("AB234C", true, false);

    CHECK(reply.kind() == LobbyReply::Kind::watch_joined);
    CHECK(reply.room_code() == "AB234C");
    CHECK(reply.white_occupied() == true);
    CHECK(reply.black_occupied() == false);
    CHECK(reply.color() == std::nullopt);
    CHECK(reply.reason() == std::nullopt);
}

TEST_CASE("watch_fail carries its reason") {
    LobbyReply reply = LobbyReply::watch_fail(LobbyReply::WatchFailure::room_not_found);

    CHECK(reply.kind() == LobbyReply::Kind::watch_fail);
    CHECK(reply.reason() == LobbyReply::WatchFailure::room_not_found);
    CHECK(reply.room_code() == std::nullopt);
    CHECK(reply.color() == std::nullopt);
    CHECK(reply.white_occupied() == std::nullopt);
    CHECK(reply.black_occupied() == std::nullopt);
}

TEST_CASE("redirect carries its room_code, host, and port") {
    LobbyReply reply = LobbyReply::redirect("AB234C", "localhost", 9003);

    CHECK(reply.kind() == LobbyReply::Kind::redirect);
    CHECK(reply.room_code() == "AB234C");
    CHECK(reply.host() == "localhost");
    CHECK(reply.port() == 9003);
    CHECK(reply.color() == std::nullopt);
}

TEST_CASE("timeout carries no fields") {
    LobbyReply reply = LobbyReply::timeout();

    CHECK(reply.kind() == LobbyReply::Kind::timeout);
    CHECK(reply.room_code() == std::nullopt);
    CHECK(reply.color() == std::nullopt);
    CHECK(reply.white_occupied() == std::nullopt);
    CHECK(reply.black_occupied() == std::nullopt);
    CHECK(reply.reason() == std::nullopt);
}


TEST_CASE("matched replies with the same room_code and color are equal") {
    CHECK(LobbyReply::matched("AB234C", Color::w) == LobbyReply::matched("AB234C", Color::w));
}

TEST_CASE("matched replies differing in room_code are not equal") {
    CHECK_FALSE(LobbyReply::matched("AB234C", Color::w) == LobbyReply::matched("XY987Z", Color::w));
}

TEST_CASE("matched replies differing in color are not equal") {
    CHECK_FALSE(LobbyReply::matched("AB234C", Color::w) == LobbyReply::matched("AB234C", Color::b));
}

TEST_CASE("a searching and a timeout are never equal") {
    CHECK_FALSE(LobbyReply::searching() == LobbyReply::timeout());
}

TEST_CASE("redirect replies with the same room_code, host, and port are equal") {
    CHECK(LobbyReply::redirect("AB234C", "localhost", 9003) == LobbyReply::redirect("AB234C", "localhost", 9003));
}

TEST_CASE("redirect replies differing in port are not equal") {
    CHECK_FALSE(LobbyReply::redirect("AB234C", "localhost", 9003) == LobbyReply::redirect("AB234C", "localhost", 9004));
}


TEST_CASE("to_line encodes searching") {
    CHECK(LobbyReply::searching().to_line() == "lobby_searching");
}

TEST_CASE("to_line encodes matched") {
    CHECK(LobbyReply::matched("AB234C", Color::w).to_line() == "lobby_matched AB234C w");
}

TEST_CASE("to_line encodes watch_joined") {
    CHECK(LobbyReply::watch_joined("AB234C", true, false).to_line() == "lobby_watch_joined AB234C 1 0");
}

TEST_CASE("to_line encodes watch_fail") {
    CHECK(LobbyReply::watch_fail(LobbyReply::WatchFailure::room_not_found).to_line() == "lobby_watch_fail room_not_found");
}

TEST_CASE("to_line encodes redirect") {
    CHECK(LobbyReply::redirect("AB234C", "localhost", 9003).to_line() == "lobby_redirect AB234C localhost 9003");
}

TEST_CASE("to_line encodes timeout") {
    CHECK(LobbyReply::timeout().to_line() == "lobby_timeout");
}

TEST_CASE("from_line is the inverse of to_line for searching") {
    CHECK(LobbyReply::from_line("lobby_searching") == LobbyReply::searching());
}

TEST_CASE("from_line is the inverse of to_line for matched") {
    CHECK(LobbyReply::from_line("lobby_matched AB234C w") == LobbyReply::matched("AB234C", Color::w));
}

TEST_CASE("from_line is the inverse of to_line for watch_joined") {
    CHECK(LobbyReply::from_line("lobby_watch_joined AB234C 1 0") == LobbyReply::watch_joined("AB234C", true, false));
}

TEST_CASE("from_line is the inverse of to_line for watch_fail") {
    CHECK(LobbyReply::from_line("lobby_watch_fail room_not_found") == LobbyReply::watch_fail(LobbyReply::WatchFailure::room_not_found));
}

TEST_CASE("from_line is the inverse of to_line for redirect") {
    CHECK(LobbyReply::from_line("lobby_redirect AB234C localhost 9003") ==
          LobbyReply::redirect("AB234C", "localhost", 9003));
}

TEST_CASE("from_line is the inverse of to_line for timeout") {
    CHECK(LobbyReply::from_line("lobby_timeout") == LobbyReply::timeout());
}

TEST_CASE("a watch failure this build does not know is kept as unknown rather than dropped") {
    std::optional<LobbyReply> reply = LobbyReply::from_line("lobby_watch_fail room_is_full");
    REQUIRE(reply.has_value());
    CHECK(reply->kind() == LobbyReply::Kind::watch_fail);
    CHECK(reply->reason() == LobbyReply::WatchFailure::unknown);
}

TEST_CASE("from_line rejects malformed or unknown input without throwing") {
    SUBCASE("searching with an extra token") {
        CHECK_FALSE(LobbyReply::from_line("lobby_searching extra").has_value());
    }
    SUBCASE("matched with a missing argument") {
        CHECK_FALSE(LobbyReply::from_line("lobby_matched AB234C").has_value());
    }
    SUBCASE("matched with an invalid color letter") {
        CHECK_FALSE(LobbyReply::from_line("lobby_matched AB234C x").has_value());
    }
    SUBCASE("watch_joined with a missing argument") {
        CHECK_FALSE(LobbyReply::from_line("lobby_watch_joined AB234C 1").has_value());
    }
    SUBCASE("watch_joined with an invalid occupied flag") {
        CHECK_FALSE(LobbyReply::from_line("lobby_watch_joined AB234C 2 0").has_value());
    }
    SUBCASE("watch_fail with a missing argument") {
        CHECK_FALSE(LobbyReply::from_line("lobby_watch_fail").has_value());
    }
    SUBCASE("timeout with an extra token") {
        CHECK_FALSE(LobbyReply::from_line("lobby_timeout extra").has_value());
    }
    SUBCASE("redirect with a missing argument") {
        CHECK_FALSE(LobbyReply::from_line("lobby_redirect AB234C localhost").has_value());
    }
    SUBCASE("redirect with a non-numeric port") {
        CHECK_FALSE(LobbyReply::from_line("lobby_redirect AB234C localhost notaport").has_value());
    }
    SUBCASE("redirect with an out-of-range port") {
        CHECK_FALSE(LobbyReply::from_line("lobby_redirect AB234C localhost 70000").has_value());
    }
    SUBCASE("unknown command") {
        CHECK_FALSE(LobbyReply::from_line("foo AB234C").has_value());
    }
    SUBCASE("blank line") {
        CHECK_FALSE(LobbyReply::from_line("").has_value());
    }
}

}
