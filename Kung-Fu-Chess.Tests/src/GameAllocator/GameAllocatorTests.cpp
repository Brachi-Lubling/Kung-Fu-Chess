#include "ThirdParty/doctest.h"

#include "allocator/GameAllocator.h"

TEST_SUITE("GameAllocator::choose_instance") {

TEST_CASE("no live instances returns nullopt") {
    std::vector<InstanceLoad> live_instances;

    CHECK_FALSE(GameAllocator::choose_instance(live_instances, 20).has_value());
}

TEST_CASE("a single instance with load below capacity returns its id") {
    std::vector<InstanceLoad> live_instances{ { "A", 5 } };

    std::optional<std::string> chosen = GameAllocator::choose_instance(live_instances, 20);

    REQUIRE(chosen.has_value());
    CHECK(*chosen == "A");
}

TEST_CASE("a single instance with load exactly at capacity is full, returns nullopt") {
    std::vector<InstanceLoad> live_instances{ { "A", 20 } };

    CHECK_FALSE(GameAllocator::choose_instance(live_instances, 20).has_value());
}

TEST_CASE("a single instance with load above capacity returns nullopt") {
    std::vector<InstanceLoad> live_instances{ { "A", 21 } };

    CHECK_FALSE(GameAllocator::choose_instance(live_instances, 20).has_value());
}

TEST_CASE("the first instance being full skips it in favor of the second instance under capacity") {
    std::vector<InstanceLoad> live_instances{ { "A", 20 }, { "B", 5 } };

    std::optional<std::string> chosen = GameAllocator::choose_instance(live_instances, 20);

    REQUIRE(chosen.has_value());
    CHECK(*chosen == "B");
}

TEST_CASE("all instances full returns nullopt") {
    std::vector<InstanceLoad> live_instances{ { "A", 20 }, { "B", 20 } };

    CHECK_FALSE(GameAllocator::choose_instance(live_instances, 20).has_value());
}

TEST_CASE("two instances under capacity choose the first by scan order, not the least loaded") {
    std::vector<InstanceLoad> live_instances{ { "A", 5 }, { "B", 0 } };

    std::optional<std::string> chosen = GameAllocator::choose_instance(live_instances, 20);

    REQUIRE(chosen.has_value());
    CHECK(*chosen == "A");
}

TEST_CASE("reversing the same two instances' input order reverses which one is chosen") {
    std::vector<InstanceLoad> live_instances{ { "B", 0 }, { "A", 5 } };

    std::optional<std::string> chosen = GameAllocator::choose_instance(live_instances, 20);

    REQUIRE(chosen.has_value());
    CHECK(*chosen == "B");
}

TEST_CASE("a capacity of exactly one accepts an empty instance and rejects an instance with one room") {
    std::vector<InstanceLoad> empty_instance{ { "A", 0 } };
    std::vector<InstanceLoad> full_instance{ { "A", 1 } };

    std::optional<std::string> chosen = GameAllocator::choose_instance(empty_instance, 1);

    REQUIRE(chosen.has_value());
    CHECK(*chosen == "A");
    CHECK_FALSE(GameAllocator::choose_instance(full_instance, 1).has_value());
}

}
