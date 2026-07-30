#include "ThirdParty/doctest.h"

#include "matchmaker/MatchmakingRequestDispatcher.h"

#include "allocator/InMemoryInstanceDirectory.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "matchmaker/MatchmakingQuery.h"
#include "matchmaker/MatchmakingQueryReply.h"

TEST_SUITE("MatchmakingRequestDispatcher") {

TEST_CASE("enqueue for the first waiting account replies waiting") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    std::string reply_line = MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::enqueue(1, 1200).to_line());

    CHECK(MatchmakingQueryReply::from_line(reply_line) == MatchmakingQueryReply::waiting());
}

TEST_CASE("the second compatible enqueue completes the pairing and both sides see the same room and instance") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::enqueue(1, 1200).to_line());
    std::string second_reply_line =
        MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::enqueue(2, 1200).to_line());
    std::string first_poll_line = MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::poll(1).to_line());

    std::optional<MatchmakingQueryReply> second_reply = MatchmakingQueryReply::from_line(second_reply_line);
    std::optional<MatchmakingQueryReply> first_reply = MatchmakingQueryReply::from_line(first_poll_line);

    REQUIRE(second_reply.has_value());
    REQUIRE(first_reply.has_value());
    CHECK(second_reply->kind() == MatchmakingQueryReply::Kind::matched);
    CHECK(first_reply->kind() == MatchmakingQueryReply::Kind::matched);
    CHECK(second_reply->room_code() == first_reply->room_code());
    CHECK(second_reply->color() != first_reply->color());
    CHECK(second_reply->instance_id() == "local");
    CHECK(first_reply->instance_id() == "local");
}

TEST_CASE("only the enqueue call that completes a pairing carries paired_account_id") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    std::string first_enqueue_line =
        MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::enqueue(1, 1200).to_line());
    std::string second_enqueue_line =
        MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::enqueue(2, 1200).to_line());
    std::string first_poll_line = MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::poll(1).to_line());

    std::optional<MatchmakingQueryReply> first_enqueue_reply = MatchmakingQueryReply::from_line(first_enqueue_line);
    std::optional<MatchmakingQueryReply> second_enqueue_reply = MatchmakingQueryReply::from_line(second_enqueue_line);
    std::optional<MatchmakingQueryReply> first_poll_reply = MatchmakingQueryReply::from_line(first_poll_line);

    REQUIRE(first_enqueue_reply.has_value());
    REQUIRE(second_enqueue_reply.has_value());
    REQUIRE(first_poll_reply.has_value());
    CHECK(first_enqueue_reply->kind() == MatchmakingQueryReply::Kind::waiting);
    CHECK(second_enqueue_reply->paired_account_id() == 1);
    // The first account's own later poll() is not the call that completed the pairing --
    // it must not carry paired_account_id, even though it's also a `matched` reply.
    CHECK(first_poll_reply->paired_account_id() == std::nullopt);
}

TEST_CASE("poll before any match forms replies waiting") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::enqueue(1, 1200).to_line());
    std::string reply_line = MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::poll(1).to_line());

    CHECK(MatchmakingQueryReply::from_line(reply_line) == MatchmakingQueryReply::waiting());
}

TEST_CASE("cancel replies cancelled(true) for a waiting account and cancelled(false) after") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::enqueue(1, 1200).to_line());
    std::string first_line = MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::cancel(1).to_line());
    std::string second_line = MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::cancel(1).to_line());

    CHECK(MatchmakingQueryReply::from_line(first_line) == MatchmakingQueryReply::cancelled(true));
    CHECK(MatchmakingQueryReply::from_line(second_line) == MatchmakingQueryReply::cancelled(false));
}

TEST_CASE("waiting_ms replies elapsed with the queue's own value") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::enqueue(1, 1200).to_line());
    std::string reply_line = MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::waiting_ms(1).to_line());

    CHECK(MatchmakingQueryReply::from_line(reply_line) == MatchmakingQueryReply::elapsed(0));
}

TEST_CASE("waiting_ms for an account nobody enqueued replies elapsed(nullopt)") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    std::string reply_line = MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::waiting_ms(999).to_line());

    CHECK(MatchmakingQueryReply::from_line(reply_line) == MatchmakingQueryReply::elapsed(std::nullopt));
}

TEST_CASE("a pairing with no live instance under capacity replies capacity_exhausted, carrying "
          "paired_account_id so a co-located other player can be notified too") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, /*active_rooms=*/5);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/5);

    MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::enqueue(1, 1200).to_line());
    std::string reply_line = MatchmakingRequestDispatcher::dispatch(matchmaker, MatchmakingQuery::enqueue(2, 1200).to_line());

    std::optional<MatchmakingQueryReply> reply = MatchmakingQueryReply::from_line(reply_line);
    REQUIRE(reply.has_value());
    CHECK(reply->kind() == MatchmakingQueryReply::Kind::capacity_exhausted);
    CHECK_FALSE(reply->room_code()->empty());
    CHECK(reply->paired_account_id() == 1);
}

TEST_CASE("a line that isn't a MatchmakingQuery replies not_found, not a crash") {
    InMemoryInstanceDirectory instances;
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    std::string reply_line = MatchmakingRequestDispatcher::dispatch(matchmaker, "garbage line");

    CHECK(MatchmakingQueryReply::from_line(reply_line) == MatchmakingQueryReply::not_found());
}

}
