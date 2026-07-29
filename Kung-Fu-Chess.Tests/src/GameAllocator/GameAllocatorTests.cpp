#include "ThirdParty/doctest.h"

#include "allocator/GameAllocator.h"

TEST_SUITE("GameAllocator::choose_shard") {

TEST_CASE("no live shards returns nullopt") {
    std::vector<ShardLoad> live_shards;

    CHECK_FALSE(GameAllocator::choose_shard(live_shards, 20).has_value());
}

TEST_CASE("a single shard with load below capacity returns its id") {
    std::vector<ShardLoad> live_shards{ { "A", 5 } };

    std::optional<std::string> chosen = GameAllocator::choose_shard(live_shards, 20);

    REQUIRE(chosen.has_value());
    CHECK(*chosen == "A");
}

TEST_CASE("a single shard with load exactly at capacity is full, returns nullopt") {
    std::vector<ShardLoad> live_shards{ { "A", 20 } };

    CHECK_FALSE(GameAllocator::choose_shard(live_shards, 20).has_value());
}

TEST_CASE("a single shard with load above capacity returns nullopt") {
    std::vector<ShardLoad> live_shards{ { "A", 21 } };

    CHECK_FALSE(GameAllocator::choose_shard(live_shards, 20).has_value());
}

TEST_CASE("the first shard being full skips it in favor of the second shard under capacity") {
    std::vector<ShardLoad> live_shards{ { "A", 20 }, { "B", 5 } };

    std::optional<std::string> chosen = GameAllocator::choose_shard(live_shards, 20);

    REQUIRE(chosen.has_value());
    CHECK(*chosen == "B");
}

TEST_CASE("all shards full returns nullopt") {
    std::vector<ShardLoad> live_shards{ { "A", 20 }, { "B", 20 } };

    CHECK_FALSE(GameAllocator::choose_shard(live_shards, 20).has_value());
}

TEST_CASE("two shards under capacity choose the first by scan order, not the least loaded") {
    std::vector<ShardLoad> live_shards{ { "A", 5 }, { "B", 0 } };

    std::optional<std::string> chosen = GameAllocator::choose_shard(live_shards, 20);

    REQUIRE(chosen.has_value());
    CHECK(*chosen == "A");
}

TEST_CASE("reversing the same two shards' input order reverses which one is chosen") {
    std::vector<ShardLoad> live_shards{ { "B", 0 }, { "A", 5 } };

    std::optional<std::string> chosen = GameAllocator::choose_shard(live_shards, 20);

    REQUIRE(chosen.has_value());
    CHECK(*chosen == "B");
}

TEST_CASE("a capacity of exactly one accepts an empty shard and rejects a shard with one room") {
    std::vector<ShardLoad> empty_shard{ { "A", 0 } };
    std::vector<ShardLoad> full_shard{ { "A", 1 } };

    std::optional<std::string> chosen = GameAllocator::choose_shard(empty_shard, 1);

    REQUIRE(chosen.has_value());
    CHECK(*chosen == "A");
    CHECK_FALSE(GameAllocator::choose_shard(full_shard, 1).has_value());
}

}
