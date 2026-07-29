#include "ThirdParty/doctest.h"

#include "lobby/InMemoryMatchHandoffStore.h"

TEST_SUITE("InMemoryMatchHandoffStore") {

TEST_CASE("an empty store has no pending match for any room code") {
    InMemoryMatchHandoffStore store;

    CHECK_FALSE(store.find("ROOM1").has_value());
}

TEST_CASE("a stored pending match round-trips exactly") {
    InMemoryMatchHandoffStore store;

    store.put(MatchHandoff{ "ROOM1", 1, 2 });

    std::optional<MatchHandoff> match = store.find("ROOM1");
    REQUIRE(match.has_value());
    CHECK(match->room_code == "ROOM1");
    CHECK(match->white_account_id == 1);
    CHECK(match->black_account_id == 2);
}

TEST_CASE("lookup is keyed by room code, so a different code sees nothing") {
    InMemoryMatchHandoffStore store;
    store.put(MatchHandoff{ "ROOM1", 1, 2 });

    CHECK_FALSE(store.find("ROOM2").has_value());
}

TEST_CASE("two distinct room codes coexist without disturbing each other") {
    InMemoryMatchHandoffStore store;

    store.put(MatchHandoff{ "ROOM1", 1, 2 });
    store.put(MatchHandoff{ "ROOM2", 3, 4 });

    std::optional<MatchHandoff> first = store.find("ROOM1");
    REQUIRE(first.has_value());
    CHECK(first->white_account_id == 1);
    CHECK(first->black_account_id == 2);

    std::optional<MatchHandoff> second = store.find("ROOM2");
    REQUIRE(second.has_value());
    CHECK(second->white_account_id == 3);
    CHECK(second->black_account_id == 4);
}

TEST_CASE("putting a second match under the same room code overwrites the first") {
    InMemoryMatchHandoffStore store;
    store.put(MatchHandoff{ "ROOM1", 1, 2 });

    store.put(MatchHandoff{ "ROOM1", 3, 4 });

    std::optional<MatchHandoff> match = store.find("ROOM1");
    REQUIRE(match.has_value());
    CHECK(match->white_account_id == 3);
    CHECK(match->black_account_id == 4);
}

TEST_CASE("remove deletes the record so a subsequent find sees nothing") {
    InMemoryMatchHandoffStore store;
    store.put(MatchHandoff{ "ROOM1", 1, 2 });

    store.remove("ROOM1");

    CHECK_FALSE(store.find("ROOM1").has_value());
}

TEST_CASE("removing a room code that was never stored is a harmless no-op") {
    InMemoryMatchHandoffStore store;
    store.put(MatchHandoff{ "ROOM1", 1, 2 });

    store.remove("ROOM_NOT_THERE");

    std::optional<MatchHandoff> match = store.find("ROOM1");
    REQUIRE(match.has_value());
    CHECK(match->white_account_id == 1);
    CHECK(match->black_account_id == 2);
}

}
