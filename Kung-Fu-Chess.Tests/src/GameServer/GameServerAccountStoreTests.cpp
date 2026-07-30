#include "ThirdParty/doctest.h"

#include <optional>
#include <string>

#include "Constants.h"
#include "allocator/InMemoryInstanceDirectory.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "auth/InMemoryAccountStore.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "server/GameServer.h"
#include "protocol/Parser.h"
#include "board/Position.h"

namespace {

const std::string kTestRoomId = "test-room";

Board make_board() {
    return Parser::parse_board({
        "bR bN .",
        ".  .  .",
        "wR .  wN",
    });
}

}

TEST_SUITE("GameServer account store injection") {

TEST_CASE("a game runs against a store with no database behind it") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);

    server.apply_command(kTestRoomId, "click 0 2");

    CHECK(server.snapshot(kTestRoomId)->selected_w == Position{ 0, 2 });
}

TEST_CASE("an account created before the server exists is visible to it") {
    InMemoryAccountStore accounts;
    const std::optional<int> created_id = accounts.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);

    CHECK(accounts.authenticate("brachi", "secret") == created_id);
    CHECK(accounts.rating(*created_id) == constants::kStartingRating);
}

TEST_CASE("the injected store outlives the server that borrowed it") {
    InMemoryAccountStore accounts;
    const std::optional<int> created_id = accounts.create_account("brachi", "secret");
    REQUIRE(created_id.has_value());

    {
        InMemoryInstanceDirectory instances;
        InMemoryMatchHandoffStore handoffs;
        InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
        GameServer server(accounts, instances, handoffs, matchmaker, make_board);
        server.apply_command(kTestRoomId, "click 0 2");
    }

    CHECK(accounts.rating(*created_id) == constants::kStartingRating);
    CHECK(accounts.authenticate("brachi", "secret") == created_id);
}

}
