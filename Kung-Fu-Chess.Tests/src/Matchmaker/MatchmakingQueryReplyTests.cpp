#include "ThirdParty/doctest.h"

#include "matchmaker/MatchmakingQueryReply.h"

TEST_SUITE("MatchmakingQueryReply") {

TEST_CASE("matched carries every field, for both colors") {
    MatchmakingQueryReply reply_w = MatchmakingQueryReply::matched("ABCD", Color::w, "local", "localhost", 9002);
    CHECK(reply_w.kind() == MatchmakingQueryReply::Kind::matched);
    CHECK(reply_w.room_code() == "ABCD");
    CHECK(reply_w.color() == Color::w);
    CHECK(reply_w.instance_id() == "local");
    CHECK(reply_w.host() == "localhost");
    CHECK(reply_w.port() == 9002);
    CHECK(reply_w.paired_account_id() == std::nullopt);

    MatchmakingQueryReply reply_b = MatchmakingQueryReply::matched("ABCD", Color::b, "shard-2", "server2", 9003);
    CHECK(reply_b.color() == Color::b);
    CHECK(reply_b.instance_id() == "shard-2");
    CHECK(reply_b.host() == "server2");
    CHECK(reply_b.port() == 9003);
}

TEST_CASE("waiting and not_found carry nothing") {
    MatchmakingQueryReply waiting = MatchmakingQueryReply::waiting();
    CHECK(waiting.kind() == MatchmakingQueryReply::Kind::waiting);
    CHECK(waiting.room_code() == std::nullopt);
    CHECK(waiting.color() == std::nullopt);
    CHECK(waiting.instance_id() == std::nullopt);
    CHECK(waiting.host() == std::nullopt);
    CHECK(waiting.port() == std::nullopt);
    CHECK(waiting.did_cancel() == std::nullopt);
    CHECK(waiting.waiting_ms() == std::nullopt);

    MatchmakingQueryReply not_found = MatchmakingQueryReply::not_found();
    CHECK(not_found.kind() == MatchmakingQueryReply::Kind::not_found);
    CHECK(not_found.room_code() == std::nullopt);
}

TEST_CASE("cancelled(true) and cancelled(false) are distinct, not collapsed to absent") {
    CHECK(MatchmakingQueryReply::cancelled(true).did_cancel() == true);
    CHECK(MatchmakingQueryReply::cancelled(false).did_cancel() == false);
    CHECK_FALSE(MatchmakingQueryReply::cancelled(true) == MatchmakingQueryReply::cancelled(false));
}

TEST_CASE("elapsed(nullopt) is the not-currently-waiting case") {
    MatchmakingQueryReply reply = MatchmakingQueryReply::elapsed(std::nullopt);
    CHECK(reply.kind() == MatchmakingQueryReply::Kind::elapsed);
    CHECK(reply.waiting_ms() == std::nullopt);
}

TEST_CASE("elapsed preserves the exact long long value, including a large one") {
    CHECK(MatchmakingQueryReply::elapsed(0).waiting_ms() == 0);
    CHECK(MatchmakingQueryReply::elapsed(3600000).waiting_ms() == 3600000);
}

TEST_CASE("to_line encodes every kind") {
    CHECK(MatchmakingQueryReply::matched("ABCD", Color::w, "local", "localhost", 9002).to_line() ==
          "mm_matched ABCD w local localhost 9002");
    CHECK(MatchmakingQueryReply::waiting().to_line() == "mm_waiting");
    CHECK(MatchmakingQueryReply::not_found().to_line() == "mm_not_found");
    CHECK(MatchmakingQueryReply::cancelled(true).to_line() == "mm_cancelled 1");
    CHECK(MatchmakingQueryReply::cancelled(false).to_line() == "mm_cancelled 0");
    CHECK(MatchmakingQueryReply::elapsed(std::nullopt).to_line() == "mm_elapsed");
    CHECK(MatchmakingQueryReply::elapsed(3600000).to_line() == "mm_elapsed 3600000");
    CHECK(MatchmakingQueryReply::capacity_exhausted("ABCD", Color::w).to_line() == "mm_capacity_exhausted ABCD w");
    CHECK(MatchmakingQueryReply::matched("ABCD", Color::w, "local", "localhost", 9002, 7).to_line() ==
          "mm_matched ABCD w local localhost 9002 7");
}

TEST_CASE("matched carries paired_account_id only when explicitly given") {
    MatchmakingQueryReply without_pairing = MatchmakingQueryReply::matched("ABCD", Color::w, "local", "localhost", 9002);
    CHECK(without_pairing.paired_account_id() == std::nullopt);

    MatchmakingQueryReply with_pairing =
        MatchmakingQueryReply::matched("ABCD", Color::w, "local", "localhost", 9002, 7);
    CHECK(with_pairing.paired_account_id() == 7);
    CHECK_FALSE(with_pairing == without_pairing);
}

TEST_CASE("capacity_exhausted carries room_code and color, no paired_account_id by default") {
    MatchmakingQueryReply reply = MatchmakingQueryReply::capacity_exhausted("ABCD", Color::w);
    CHECK(reply.kind() == MatchmakingQueryReply::Kind::capacity_exhausted);
    CHECK(reply.room_code() == "ABCD");
    CHECK(reply.color() == Color::w);
    CHECK(reply.instance_id() == std::nullopt);
    CHECK(reply.paired_account_id() == std::nullopt);
    CHECK(MatchmakingQueryReply::from_line("mm_capacity_exhausted ABCD w") == reply);
}

TEST_CASE("capacity_exhausted can also carry paired_account_id and round-trips") {
    MatchmakingQueryReply reply = MatchmakingQueryReply::capacity_exhausted("ABCD", Color::w, 7);
    CHECK(reply.paired_account_id() == 7);
    CHECK(reply.to_line() == "mm_capacity_exhausted ABCD w 7");
    CHECK(MatchmakingQueryReply::from_line("mm_capacity_exhausted ABCD w 7") == reply);
    CHECK_FALSE(reply == MatchmakingQueryReply::capacity_exhausted("ABCD", Color::w));
}

TEST_CASE("from_line is the inverse of to_line for every kind") {
    CHECK(MatchmakingQueryReply::from_line("mm_matched ABCD w local localhost 9002") ==
          MatchmakingQueryReply::matched("ABCD", Color::w, "local", "localhost", 9002));
    CHECK(MatchmakingQueryReply::from_line("mm_matched ABCD b shard-2 server2 9003") ==
          MatchmakingQueryReply::matched("ABCD", Color::b, "shard-2", "server2", 9003));
    CHECK(MatchmakingQueryReply::from_line("mm_waiting") == MatchmakingQueryReply::waiting());
    CHECK(MatchmakingQueryReply::from_line("mm_not_found") == MatchmakingQueryReply::not_found());
    CHECK(MatchmakingQueryReply::from_line("mm_cancelled 1") == MatchmakingQueryReply::cancelled(true));
    CHECK(MatchmakingQueryReply::from_line("mm_cancelled 0") == MatchmakingQueryReply::cancelled(false));
    CHECK(MatchmakingQueryReply::from_line("mm_elapsed") == MatchmakingQueryReply::elapsed(std::nullopt));
    CHECK(MatchmakingQueryReply::from_line("mm_elapsed 3600000") == MatchmakingQueryReply::elapsed(3600000));
    CHECK(MatchmakingQueryReply::from_line("mm_matched ABCD w local localhost 9002 7") ==
          MatchmakingQueryReply::matched("ABCD", Color::w, "local", "localhost", 9002, 7));
}

TEST_CASE("operator== distinguishes matched replies differing in only one field") {
    MatchmakingQueryReply base = MatchmakingQueryReply::matched("ABCD", Color::w, "local", "localhost", 9002);
    CHECK_FALSE(base == MatchmakingQueryReply::matched("WXYZ", Color::w, "local", "localhost", 9002));
    CHECK_FALSE(base == MatchmakingQueryReply::matched("ABCD", Color::b, "local", "localhost", 9002));
    CHECK_FALSE(base == MatchmakingQueryReply::matched("ABCD", Color::w, "shard-2", "localhost", 9002));
    CHECK_FALSE(base == MatchmakingQueryReply::matched("ABCD", Color::w, "local", "server2", 9002));
    CHECK_FALSE(base == MatchmakingQueryReply::matched("ABCD", Color::w, "local", "localhost", 9003));
}

TEST_CASE("from_line rejects malformed or unknown input without throwing") {
    SUBCASE("unknown token") {
        CHECK_FALSE(MatchmakingQueryReply::from_line("bogus 1 2").has_value());
    }
    SUBCASE("matched missing its port") {
        CHECK_FALSE(MatchmakingQueryReply::from_line("mm_matched ABCD w local localhost").has_value());
    }
    SUBCASE("matched with a non-numeric paired_account_id") {
        CHECK_FALSE(MatchmakingQueryReply::from_line("mm_matched ABCD w local localhost 9002 abc").has_value());
    }
    SUBCASE("capacity_exhausted missing its color") {
        CHECK_FALSE(MatchmakingQueryReply::from_line("mm_capacity_exhausted ABCD").has_value());
    }
    SUBCASE("capacity_exhausted with a non-numeric paired_account_id") {
        CHECK_FALSE(MatchmakingQueryReply::from_line("mm_capacity_exhausted ABCD w abc").has_value());
    }
    SUBCASE("cancelled with a non-boolean token") {
        CHECK_FALSE(MatchmakingQueryReply::from_line("mm_cancelled 2").has_value());
    }
    SUBCASE("blank line") {
        CHECK_FALSE(MatchmakingQueryReply::from_line("").has_value());
    }
}

}
