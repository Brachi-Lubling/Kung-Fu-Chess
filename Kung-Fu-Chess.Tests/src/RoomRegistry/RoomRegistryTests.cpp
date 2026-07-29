#include "ThirdParty/doctest.h"

#include <algorithm>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "board/Position.h"
#include "protocol/Parser.h"
#include "server/RoomRegistry.h"

namespace {

Board make_board() {
    return Parser::parse_board({
        "bR bN .",
        ".  .  .",
        "wR .  wN",
    });
}

std::optional<size_t> partition_holding(RoomRegistry& registry, const std::string& room_id) {
    for (size_t i = 0; i < registry.partition_count(); ++i) {
        for (const RoomRegistry::Entry& entry : registry.rooms_in_partition(i)) {
            if (entry.room_id == room_id) {
                return i;
            }
        }
    }
    return std::nullopt;
}

}

TEST_SUITE("RoomRegistry::get_or_create") {

TEST_CASE("creating a room for a new room_id returns a room whose snapshot matches the test board") {
    RoomRegistry registry(1, make_board);

    GameSnapshot snap = registry.get_or_create("A").snapshot();

    CHECK(snap.board_width == 3);
    CHECK(snap.board_height == 3);
    CHECK(snap.pieces.size() == 4);
}

TEST_CASE("calling get_or_create twice for the same room_id returns the same room instance") {
    RoomRegistry registry(1, make_board);
    registry.get_or_create("A").apply_command("click 0 2", Color::w);

    GameRoom& room = registry.get_or_create("A");

    CHECK(room.snapshot().selected_w == Position{ 0, 2 });
}

TEST_CASE("two different room_ids get independent rooms") {
    RoomRegistry registry(1, make_board);
    registry.get_or_create("A").apply_command("click 0 2", Color::w);

    GameRoom& room_b = registry.get_or_create("B");

    CHECK(room_b.snapshot().selected_w == std::nullopt);
}

}

TEST_SUITE("RoomRegistry::find") {

TEST_CASE("find on a room_id never created returns nullptr") {
    RoomRegistry registry(1, make_board);

    CHECK(registry.find("A") == nullptr);
}

TEST_CASE("find after get_or_create returns the same room") {
    RoomRegistry registry(1, make_board);
    registry.get_or_create("A").apply_command("click 0 2", Color::w);

    GameRoom* room = registry.find("A");

    REQUIRE(room != nullptr);
    CHECK(room->snapshot().selected_w == Position{ 0, 2 });
}

}

TEST_SUITE("RoomRegistry::rooms_in_partition") {

TEST_CASE("a fresh registry reports every partition index empty") {
    RoomRegistry registry(4, make_board);

    for (size_t i = 0; i < 4; ++i) {
        CHECK(registry.rooms_in_partition(i).empty());
    }
}

TEST_CASE("partition_count returns the value passed to the constructor") {
    RoomRegistry registry(4, make_board);

    CHECK(registry.partition_count() == 4);
}

TEST_CASE("creating one room appears in exactly one partition's list") {
    RoomRegistry registry(4, make_board);

    GameRoom& room = registry.get_or_create("A");

    size_t total = 0;
    for (size_t i = 0; i < 4; ++i) {
        for (const RoomRegistry::Entry& entry : registry.rooms_in_partition(i)) {
            ++total;
            CHECK(entry.room_id == "A");
            CHECK(entry.room == &room);
        }
    }
    CHECK(total == 1);
}

TEST_CASE("creating 8 distinct room_ids spreads them across partitions with no duplicates") {
    RoomRegistry registry(4, make_board);
    for (int i = 0; i < 8; ++i) {
        registry.get_or_create("room" + std::to_string(i));
    }

    size_t total = 0;
    std::vector<std::string> seen;
    for (size_t i = 0; i < 4; ++i) {
        for (const RoomRegistry::Entry& entry : registry.rooms_in_partition(i)) {
            ++total;
            CHECK(std::find(seen.begin(), seen.end(), entry.room_id) == seen.end());
            seen.push_back(entry.room_id);
        }
    }
    CHECK(total == 8);
}

TEST_CASE("assignment is deterministic across separate instances") {
    RoomRegistry first(4, make_board);
    first.get_or_create("A");
    std::optional<size_t> first_partition = partition_holding(first, "A");

    RoomRegistry second(4, make_board);
    second.get_or_create("A");
    std::optional<size_t> second_partition = partition_holding(second, "A");

    REQUIRE(first_partition.has_value());
    REQUIRE(second_partition.has_value());
    CHECK(first_partition == second_partition);
}

}

TEST_SUITE("RoomRegistry::size") {

TEST_CASE("a fresh registry reports zero rooms") {
    RoomRegistry registry(4, make_board);

    CHECK(registry.size() == 0);
}

TEST_CASE("creating a new room_id increments the total") {
    RoomRegistry registry(4, make_board);
    registry.get_or_create("A");

    registry.get_or_create("B");

    CHECK(registry.size() == 2);
}

TEST_CASE("repeated get_or_create for an existing room_id does not increment the total") {
    RoomRegistry registry(4, make_board);
    registry.get_or_create("A");

    registry.get_or_create("A");

    CHECK(registry.size() == 1);
}

}

TEST_SUITE("RoomRegistry::concurrency") {

TEST_CASE("many threads racing get_or_create for the same room_id create only one room") {
    RoomRegistry registry(4, make_board);

    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t) {
        threads.emplace_back([&registry]() {
            for (int i = 0; i < 100; ++i) {
                registry.get_or_create("A");
            }
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }

    size_t total = 0;
    for (size_t i = 0; i < registry.partition_count(); ++i) {
        total += registry.rooms_in_partition(i).size();
    }
    CHECK(total == 1);
}

}
