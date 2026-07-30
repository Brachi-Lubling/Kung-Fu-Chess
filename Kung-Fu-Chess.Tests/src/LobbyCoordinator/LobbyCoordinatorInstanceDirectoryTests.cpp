#include "ThirdParty/doctest.h"

#include <atomic>
#include <optional>
#include <string>
#include <vector>

#include "Constants.h"
#include "allocator/InMemoryInstanceDirectory.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "auth/InMemoryAccountStore.h"
#include "lobby/LobbyCoordinator.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "protocol/Parser.h"

namespace {

Board make_board() {
    return Parser::parse_board({
        "bR bN .",
        ".  .  .",
        "wR .  wN",
    });
}

struct TestClient {
    ConnectionId id;
};

ConnectionId allocate_connection_id() {
    static std::atomic<ConnectionId> next{ 1 };
    return next++;
}

TestClient log_in_client(SessionStore& sessions, int account_id) {
    ConnectionId id = allocate_connection_id();
    sessions.open(id);
    sessions.set_account_id(id, account_id);
    return TestClient{ id };
}

int create_account(AccountStore& accounts, const std::string& username) {
    std::optional<int> account_id = accounts.create_account(username, "pw");
    REQUIRE(account_id.has_value());
    return *account_id;
}

int active_rooms_of(const InMemoryInstanceDirectory& directory, const std::string& instance_id) {
    for (const InstanceLoad& load : directory.live_instances()) {
        if (load.instance_id == instance_id) {
            return load.active_rooms;
        }
    }
    FAIL("no live instance found");
    return -1;
}

}

TEST_SUITE("LobbyCoordinator::InstanceDirectory") {

TEST_CASE("construction reports an immediate heartbeat, before any tick or play") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    rooms.get_or_create("PRE");
    SessionStore sessions;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);

    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {});

    std::vector<InstanceLoad> live = instances.live_instances();
    REQUIRE(live.size() == 1);
    CHECK(live[0].instance_id == "local");
    CHECK(live[0].active_rooms == 1);
}

TEST_CASE("a match reads capacity through the injected directory, not a hardcoded value") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, 1);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {});

    const int account_a = create_account(accounts, "alice");
    const int account_b = create_account(accounts, "bob");
    TestClient client_a = log_in_client(sessions, account_a);
    TestClient client_b = log_in_client(sessions, account_b);

    lobby.try_handle(client_a.id, account_a, "play");
    lobby.try_handle(client_b.id, account_b, "play");

    CHECK(rooms.size() == 1);
    REQUIRE(sessions.find(client_a.id)->room_id.has_value());
    CHECK(sessions.find(client_a.id)->room_id == sessions.find(client_b.id)->room_id);
}

TEST_CASE("below the throttle interval, tick() does not re-report a changed room count") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, 5);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {});

    const int account_a = create_account(accounts, "alice");
    const int account_b = create_account(accounts, "bob");
    TestClient client_a = log_in_client(sessions, account_a);
    TestClient client_b = log_in_client(sessions, account_b);
    lobby.try_handle(client_a.id, account_a, "play");
    lobby.try_handle(client_b.id, account_b, "play");
    REQUIRE(rooms.size() == 1);

    lobby.tick(constants::kInstanceHeartbeatIntervalMs - 1);

    CHECK(active_rooms_of(instances, "local") == 0);
}

TEST_CASE("at the exact interval boundary, tick() re-reports the fresh room count") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, 5);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {});

    const int account_a = create_account(accounts, "alice");
    const int account_b = create_account(accounts, "bob");
    TestClient client_a = log_in_client(sessions, account_a);
    TestClient client_b = log_in_client(sessions, account_b);
    lobby.try_handle(client_a.id, account_a, "play");
    lobby.try_handle(client_b.id, account_b, "play");
    REQUIRE(rooms.size() == 1);
    lobby.tick(constants::kInstanceHeartbeatIntervalMs - 1);
    REQUIRE(active_rooms_of(instances, "local") == 0);

    lobby.tick(1);

    CHECK(active_rooms_of(instances, "local") == 1);
}

TEST_CASE("the throttle accumulates across multiple sub-interval ticks") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, 5);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {});
    REQUIRE(active_rooms_of(instances, "local") == 0);

    lobby.tick(constants::kInstanceHeartbeatIntervalMs / 2);
    CHECK(active_rooms_of(instances, "local") == 0);

    const int account_a = create_account(accounts, "alice");
    const int account_b = create_account(accounts, "bob");
    TestClient client_a = log_in_client(sessions, account_a);
    TestClient client_b = log_in_client(sessions, account_b);
    lobby.try_handle(client_a.id, account_a, "play");
    lobby.try_handle(client_b.id, account_b, "play");
    REQUIRE(rooms.size() == 1);

    lobby.tick(constants::kInstanceHeartbeatIntervalMs / 2);

    CHECK(active_rooms_of(instances, "local") == 1);
}

TEST_CASE("instance_id defaults to local when unspecified") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);

    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {});

    std::vector<InstanceLoad> live = instances.live_instances();
    REQUIRE(live.size() == 1);
    CHECK(live[0].instance_id == "local");
}

TEST_CASE("instance_id is honored when supplied") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);

    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {},
                            nullptr, "instance-b");

    std::vector<InstanceLoad> live = instances.live_instances();
    REQUIRE(live.size() == 1);
    CHECK(live[0].instance_id == "instance-b");
}

TEST_CASE("host and port default to the standard server address when unspecified") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);

    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {});

    std::vector<InstanceLoad> live = instances.live_instances();
    REQUIRE(live.size() == 1);
    CHECK(live[0].host == constants::kServerHost);
    CHECK(live[0].port == constants::kServerPort);
}

TEST_CASE("host and port are honored when supplied") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);

    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {},
                            nullptr, "instance-b", "shard2.internal", 9010);

    std::vector<InstanceLoad> live = instances.live_instances();
    REQUIRE(live.size() == 1);
    CHECK(live[0].host == "shard2.internal");
    CHECK(live[0].port == 9010);
}

}
