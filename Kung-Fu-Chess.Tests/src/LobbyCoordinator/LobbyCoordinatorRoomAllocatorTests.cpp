#include "ThirdParty/doctest.h"

#include <optional>
#include <string>
#include <vector>

#include "allocator/InMemoryInstanceDirectory.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "auth/InMemoryAccountStore.h"
#include "Constants.h"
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

int create_account(AccountStore& accounts, const std::string& username) {
    std::optional<int> account_id = accounts.create_account(username, "pw");
    REQUIRE(account_id.has_value());
    return *account_id;
}

class RecordingAllocator {
public:
    explicit RecordingAllocator(RoomRegistry& rooms) : rooms_(rooms) {
    }

    LobbyCoordinator::RoomAllocator as_allocator() {
        return [this](const std::string& room_code) -> GameRoom& {
            room_codes_.push_back(room_code);
            return rooms_.get_or_create(room_code);
        };
    }

    const std::vector<std::string>& room_codes() const {
        return room_codes_;
    }

private:
    RoomRegistry& rooms_;
    std::vector<std::string> room_codes_;
};

}

TEST_SUITE("LobbyCoordinator::RoomAllocator") {

TEST_CASE("a fresh match invokes the allocator exactly once with the matched room code") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    RecordingAllocator allocator(rooms);
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(
        rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {},
        allocator.as_allocator());

    const int account_a = create_account(accounts, "alice");
    const int account_b = create_account(accounts, "bob");
    sessions.open(1);
    sessions.open(2);
    sessions.set_account_id(1, account_a);
    sessions.set_account_id(2, account_b);

    lobby.try_handle(1, account_a, "play");
    lobby.try_handle(2, account_b, "play");

    REQUIRE(allocator.room_codes().size() == 1);
    CHECK_FALSE(allocator.room_codes()[0].empty());
}

TEST_CASE("a lone waiter with no match yet never invokes the allocator") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    RecordingAllocator allocator(rooms);
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(
        rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {},
        allocator.as_allocator());

    const int account_id = create_account(accounts, "alice");
    sessions.open(1);
    sessions.set_account_id(1, account_id);

    lobby.try_handle(1, account_id, "play");

    CHECK(allocator.room_codes().empty());
}

TEST_CASE("watching an existing room never invokes the allocator") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    rooms.get_or_create("R1");
    SessionStore sessions;
    RecordingAllocator allocator(rooms);
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(
        rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {},
        allocator.as_allocator());

    sessions.open(1);

    lobby.try_handle(1, 7, "watch R1");

    CHECK(allocator.room_codes().empty());
}

TEST_CASE("watching a nonexistent room code never invokes the allocator") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    RecordingAllocator allocator(rooms);
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(
        rooms, sessions, accounts, instances, handoffs, matchmaker, [](ConnectionId, const std::string&) {},
        allocator.as_allocator());

    sessions.open(1);

    lobby.try_handle(1, 7, "watch NOPE01");

    CHECK(allocator.room_codes().empty());
}

}
