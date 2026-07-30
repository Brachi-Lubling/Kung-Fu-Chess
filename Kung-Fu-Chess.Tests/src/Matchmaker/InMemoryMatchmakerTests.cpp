#include "ThirdParty/doctest.h"

#include "matchmaker/InMemoryMatchmaker.h"

#include "allocator/InMemoryInstanceDirectory.h"

TEST_SUITE("InMemoryMatchmaker") {

TEST_CASE("enqueue returns no own_outcome for the first waiting account") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    EnqueueOutcome outcome = matchmaker.enqueue(1, 1200);

    CHECK(outcome.own_outcome == std::nullopt);
    CHECK(outcome.paired_account_id == std::nullopt);
}

TEST_CASE("a second compatible-rating enqueue completes the pairing: returns the first account's id and its own "
          "match immediately") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    matchmaker.enqueue(1, 1200);
    EnqueueOutcome second = matchmaker.enqueue(2, 1200);

    REQUIRE(second.paired_account_id == 1);
    REQUIRE(second.own_outcome.has_value());
    CHECK_FALSE(second.own_outcome->room_code.empty());
    CHECK(second.own_outcome->instance_id == "local");
}

TEST_CASE("poll returns nullopt before a match forms") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    matchmaker.enqueue(1, 1200);

    CHECK(matchmaker.poll(1) == std::nullopt);
}

TEST_CASE("the waiting account's later poll and the completing account's own_outcome agree on room and instance, "
          "with opposite colors") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    matchmaker.enqueue(1, 1200);
    EnqueueOutcome second = matchmaker.enqueue(2, 1200);
    std::optional<MatchedInstance> first = matchmaker.poll(1);

    REQUIRE(first.has_value());
    REQUIRE(second.own_outcome.has_value());
    CHECK(first->room_code == second.own_outcome->room_code);
    CHECK(first->color != second.own_outcome->color);
    CHECK(first->instance_id == "local");
    CHECK(second.own_outcome->instance_id == "local");
    CHECK(first->host == "localhost");
    CHECK(first->port == 9002);
    CHECK(second.own_outcome->host == first->host);
    CHECK(second.own_outcome->port == first->port);
}

TEST_CASE("poll consumes the match once, like MatchmakingQueue::poll") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    matchmaker.enqueue(1, 1200);
    matchmaker.enqueue(2, 1200);
    matchmaker.poll(1);

    CHECK(matchmaker.poll(1) == std::nullopt);
}

TEST_CASE("a completing enqueue's own_outcome is not repeatable via a later poll for the same account") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    matchmaker.enqueue(1, 1200);
    matchmaker.enqueue(2, 1200);

    CHECK(matchmaker.poll(2) == std::nullopt);
}

TEST_CASE("when no live instance has room, the match still resolves but with no instance placement") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, /*active_rooms=*/5);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/5);

    matchmaker.enqueue(1, 1200);
    matchmaker.enqueue(2, 1200);

    std::optional<MatchedInstance> outcome = matchmaker.poll(1);

    REQUIRE(outcome.has_value());
    CHECK_FALSE(outcome->room_code.empty());
    CHECK(outcome->instance_id == std::nullopt);
    CHECK(outcome->host == std::nullopt);
    CHECK(outcome->port == std::nullopt);
}

TEST_CASE("tick advances the clock waiting_ms reports against") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    matchmaker.enqueue(1, 1200);
    matchmaker.tick(500);
    matchmaker.tick(250);

    CHECK(matchmaker.waiting_ms(1) == 750);
}

TEST_CASE("cancel and waiting_ms pass through to the underlying queue") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    matchmaker.enqueue(1, 1200);

    CHECK(matchmaker.waiting_ms(1) == 0);
    CHECK(matchmaker.cancel(1) == true);
    CHECK(matchmaker.cancel(1) == false);
    CHECK(matchmaker.waiting_ms(1) == std::nullopt);
}

}
