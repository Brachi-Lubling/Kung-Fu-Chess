#include "ThirdParty/doctest.h"

#include "matchmaker/MatchmakingQuery.h"

TEST_SUITE("MatchmakingQuery") {

TEST_CASE("enqueue carries its account_id and rating") {
    MatchmakingQuery query = MatchmakingQuery::enqueue(42, 1500);

    CHECK(query.kind() == MatchmakingQuery::Kind::enqueue);
    CHECK(query.account_id() == 42);
    CHECK(query.rating() == 1500);
}

TEST_CASE("poll/cancel/waiting_ms carry only their account_id") {
    CHECK(MatchmakingQuery::poll(42).rating() == std::nullopt);
    CHECK(MatchmakingQuery::cancel(42).rating() == std::nullopt);
    CHECK(MatchmakingQuery::waiting_ms(42).rating() == std::nullopt);

    CHECK(MatchmakingQuery::poll(42).kind() == MatchmakingQuery::Kind::poll);
    CHECK(MatchmakingQuery::cancel(42).kind() == MatchmakingQuery::Kind::cancel);
    CHECK(MatchmakingQuery::waiting_ms(42).kind() == MatchmakingQuery::Kind::waiting_ms);
}

TEST_CASE("to_line encodes every kind") {
    CHECK(MatchmakingQuery::enqueue(42, 1500).to_line() == "mm_enqueue 42 1500");
    CHECK(MatchmakingQuery::poll(42).to_line() == "mm_poll 42");
    CHECK(MatchmakingQuery::cancel(42).to_line() == "mm_cancel 42");
    CHECK(MatchmakingQuery::waiting_ms(42).to_line() == "mm_waiting_ms 42");
}

TEST_CASE("from_line is the inverse of to_line for every kind") {
    CHECK(MatchmakingQuery::from_line("mm_enqueue 42 1500") == MatchmakingQuery::enqueue(42, 1500));
    CHECK(MatchmakingQuery::from_line("mm_poll 42") == MatchmakingQuery::poll(42));
    CHECK(MatchmakingQuery::from_line("mm_cancel 42") == MatchmakingQuery::cancel(42));
    CHECK(MatchmakingQuery::from_line("mm_waiting_ms 42") == MatchmakingQuery::waiting_ms(42));
}

TEST_CASE("account_id 0 and a negative account_id both round-trip exactly") {
    CHECK(MatchmakingQuery::from_line("mm_poll 0") == MatchmakingQuery::poll(0));
    CHECK(MatchmakingQuery::from_line("mm_poll -7") == MatchmakingQuery::poll(-7));
}

TEST_CASE("operator== is field- and kind-sensitive, not just account_id-sensitive") {
    CHECK_FALSE(MatchmakingQuery::enqueue(1, 100) == MatchmakingQuery::enqueue(1, 200));
    CHECK_FALSE(MatchmakingQuery::enqueue(1, 100) == MatchmakingQuery::poll(1));
}

TEST_CASE("from_line rejects malformed or unknown input without throwing") {
    SUBCASE("unrecognized kind token") {
        CHECK_FALSE(MatchmakingQuery::from_line("bogus 1 2").has_value());
    }
    SUBCASE("enqueue missing its rating field") {
        CHECK_FALSE(MatchmakingQuery::from_line("mm_enqueue 42").has_value());
    }
    SUBCASE("non-numeric account_id") {
        CHECK_FALSE(MatchmakingQuery::from_line("mm_enqueue abc 1500").has_value());
    }
    SUBCASE("blank line") {
        CHECK_FALSE(MatchmakingQuery::from_line("").has_value());
    }
}

}
