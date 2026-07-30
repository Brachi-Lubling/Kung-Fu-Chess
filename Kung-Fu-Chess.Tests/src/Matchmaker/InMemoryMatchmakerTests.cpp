#include "ThirdParty/doctest.h"

#include "matchmaker/InMemoryMatchmaker.h"

#include "allocator/InMemoryInstanceDirectory.h"

TEST_SUITE("InMemoryMatchmaker") {

TEST_CASE("enqueue returns nullopt for the first waiting account") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    CHECK(matchmaker.enqueue(1, 1200) == std::nullopt);
}

TEST_CASE("a second compatible-rating enqueue completes the pairing and returns the first account's id") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    matchmaker.enqueue(1, 1200);
    std::optional<int> paired = matchmaker.enqueue(2, 1200);

    CHECK(paired == 1);
}

TEST_CASE("poll returns nullopt before a match forms") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    matchmaker.enqueue(1, 1200);

    CHECK(matchmaker.poll(1) == std::nullopt);
}

TEST_CASE("both paired accounts' polls resolve the same room and the same live instance") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "localhost", 9002, 0);
    InMemoryMatchmaker matchmaker(instances, /*capacity_per_instance=*/20);

    matchmaker.enqueue(1, 1200);
    matchmaker.enqueue(2, 1200);

    std::optional<MatchedInstance> first = matchmaker.poll(1);
    std::optional<MatchedInstance> second = matchmaker.poll(2);

    REQUIRE(first.has_value());
    REQUIRE(second.has_value());
    CHECK(first->room_code == second->room_code);
    CHECK(first->color != second->color);
    CHECK(first->instance_id == "local");
    CHECK(second->instance_id == "local");
    CHECK(first->host == "localhost");
    CHECK(first->port == 9002);
    CHECK(second->host == first->host);
    CHECK(second->port == first->port);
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
