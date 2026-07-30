#include "ThirdParty/doctest.h"

#include <atomic>
#include <optional>
#include <string>
#include <vector>

#include "allocator/InMemoryInstanceDirectory.h"
#include "auth/InMemoryAccountStore.h"
#include "Constants.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "lobby/LobbyCoordinator.h"
#include "lobby/LobbyReply.h"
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

struct SentReply {
    ConnectionId id;
    std::string line;
};

struct TestClient {
    ConnectionId id;
};

ConnectionId allocate_connection_id() {
    static std::atomic<ConnectionId> next{ 1 };
    return next++;
}

TestClient open_client(SessionStore& sessions) {
    ConnectionId id = allocate_connection_id();
    sessions.open(id);
    return TestClient{ id };
}

TestClient log_in_client(SessionStore& sessions, int account_id) {
    TestClient client = open_client(sessions);
    sessions.set_account_id(client.id, account_id);
    return client;
}

int create_account(AccountStore& accounts, const std::string& username) {
    std::optional<int> account_id = accounts.create_account(username, "pw");
    REQUIRE(account_id.has_value());
    return *account_id;
}

}

TEST_SUITE("LobbyCoordinator::resume") {

TEST_CASE("resuming as the white account of a pending handoff seats them white and replies matched") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker,
                            [&sent](ConnectionId id, const std::string& line) { sent.push_back(SentReply{ id, line }); });
    const int white_id = create_account(accounts, "alice");
    const int black_id = create_account(accounts, "bob");
    handoffs.put(MatchHandoff{ "ROOM1", white_id, black_id });
    TestClient client = log_in_client(sessions, white_id);

    lobby.try_handle(client.id, white_id, "resume ROOM1");

    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::matched("ROOM1", Color::w).to_line());
    CHECK(sessions.find(client.id)->room_id == "ROOM1");
}

TEST_CASE("resuming as the black account of a pending handoff seats them black and replies matched") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker,
                            [&sent](ConnectionId id, const std::string& line) { sent.push_back(SentReply{ id, line }); });
    const int white_id = create_account(accounts, "alice");
    const int black_id = create_account(accounts, "bob");
    handoffs.put(MatchHandoff{ "ROOM1", white_id, black_id });
    TestClient client = log_in_client(sessions, black_id);

    lobby.try_handle(client.id, black_id, "resume ROOM1");

    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::matched("ROOM1", Color::b).to_line());
    CHECK(sessions.find(client.id)->room_id == "ROOM1");
}

TEST_CASE("resuming a room code with no pending handoff replies server_busy and creates no room") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker,
                            [&sent](ConnectionId id, const std::string& line) { sent.push_back(SentReply{ id, line }); });
    const int account_id = create_account(accounts, "alice");
    TestClient client = log_in_client(sessions, account_id);

    lobby.try_handle(client.id, account_id, "resume NOPE01");

    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::play_fail(LobbyReply::PlayFailure::server_busy).to_line());
    CHECK(rooms.size() == 0);
    CHECK(sessions.find(client.id)->room_id == std::nullopt);
}

TEST_CASE("resuming with an account that is neither seat of the handoff replies server_busy") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker,
                            [&sent](ConnectionId id, const std::string& line) { sent.push_back(SentReply{ id, line }); });
    const int white_id = create_account(accounts, "alice");
    const int black_id = create_account(accounts, "bob");
    const int stranger_id = create_account(accounts, "carl");
    handoffs.put(MatchHandoff{ "ROOM1", white_id, black_id });
    TestClient client = log_in_client(sessions, stranger_id);

    lobby.try_handle(client.id, stranger_id, "resume ROOM1");

    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::play_fail(LobbyReply::PlayFailure::server_busy).to_line());
    CHECK(sessions.find(client.id)->room_id == std::nullopt);
}

TEST_CASE("the handoff is only removed once both seats have resumed") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker,
                            [&sent](ConnectionId id, const std::string& line) { sent.push_back(SentReply{ id, line }); });
    const int white_id = create_account(accounts, "alice");
    const int black_id = create_account(accounts, "bob");
    handoffs.put(MatchHandoff{ "ROOM1", white_id, black_id });
    TestClient white_client = log_in_client(sessions, white_id);
    TestClient black_client = log_in_client(sessions, black_id);

    lobby.try_handle(white_client.id, white_id, "resume ROOM1");
    CHECK(handoffs.find("ROOM1").has_value());

    lobby.try_handle(black_client.id, black_id, "resume ROOM1");
    CHECK_FALSE(handoffs.find("ROOM1").has_value());
}

}
