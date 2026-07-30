#include "ThirdParty/doctest.h"

#include <atomic>
#include <optional>
#include <string>
#include <vector>

#include "allocator/InMemoryInstanceDirectory.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "auth/InMemoryAccountStore.h"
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

TEST_SUITE("LobbyCoordinator::capacity") {

TEST_CASE("capacity available, two compatible players still match into a new room") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, 1);
    LobbyCoordinator lobby(
        rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
            sent.push_back(SentReply{ id, line });
        });

    const int account_a = create_account(accounts, "alice");
    const int account_b = create_account(accounts, "bob");
    TestClient client_a = log_in_client(sessions, account_a);
    TestClient client_b = log_in_client(sessions, account_b);

    lobby.try_handle(client_a.id, account_a, "play");
    lobby.try_handle(client_b.id, account_b, "play");

    CHECK(rooms.size() == 1);
    REQUIRE(sessions.find(client_a.id)->room_id.has_value());
    REQUIRE(sessions.find(client_b.id)->room_id.has_value());
    CHECK(sessions.find(client_a.id)->room_id == sessions.find(client_b.id)->room_id);
}

TEST_CASE("capacity exactly exhausted at match time rejects both players with server_busy") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    rooms.get_or_create("PRE");
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, 1);
    LobbyCoordinator lobby(
        rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
            sent.push_back(SentReply{ id, line });
        });

    const int account_c = create_account(accounts, "carl");
    const int account_d = create_account(accounts, "dana");
    TestClient client_c = log_in_client(sessions, account_c);
    TestClient client_d = log_in_client(sessions, account_d);

    lobby.try_handle(client_c.id, account_c, "play");
    lobby.try_handle(client_d.id, account_d, "play");

    const std::string busy = LobbyReply::play_fail(LobbyReply::PlayFailure::server_busy).to_line();
    REQUIRE(sent.size() == 3);
    CHECK(sent[0].line == LobbyReply::searching().to_line());
    CHECK(sent[1].id == client_d.id);
    CHECK(sent[1].line == busy);
    CHECK(sent[2].id == client_c.id);
    CHECK(sent[2].line == busy);
    CHECK(rooms.size() == 1);
    CHECK(sessions.find(client_c.id)->room_id == std::nullopt);
    CHECK(sessions.find(client_d.id)->room_id == std::nullopt);
}

TEST_CASE("one room of headroom just under capacity still lets a match through") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    rooms.get_or_create("PRE");
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, 2);
    LobbyCoordinator lobby(
        rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
            sent.push_back(SentReply{ id, line });
        });

    const int account_e = create_account(accounts, "erin");
    const int account_f = create_account(accounts, "frank");
    TestClient client_e = log_in_client(sessions, account_e);
    TestClient client_f = log_in_client(sessions, account_f);

    lobby.try_handle(client_e.id, account_e, "play");
    lobby.try_handle(client_f.id, account_f, "play");

    CHECK(rooms.size() == 2);
    REQUIRE(sessions.find(client_e.id)->room_id.has_value());
    REQUIRE(sessions.find(client_f.id)->room_id.has_value());
    CHECK(sessions.find(client_e.id)->room_id == sessions.find(client_f.id)->room_id);
}

TEST_CASE("the capacity gate never fires before a match actually exists") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, 0);
    LobbyCoordinator lobby(
        rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
            sent.push_back(SentReply{ id, line });
        });

    const int account_g = create_account(accounts, "gina");
    TestClient client_g = log_in_client(sessions, account_g);

    lobby.try_handle(client_g.id, account_g, "play");

    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::searching().to_line());
    CHECK(rooms.size() == 0);
}

TEST_CASE("a foreign instance having room redirects both players there instead of overshooting this instance's "
          "own capacity") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    rooms.get_or_create("PRE");
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, 1);
    LobbyCoordinator lobby(
        rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
            sent.push_back(SentReply{ id, line });
        });
    instances.report_heartbeat("shard-2", "localhost", 9003, 0);

    const int account_c = create_account(accounts, "carl");
    const int account_d = create_account(accounts, "dana");
    TestClient client_c = log_in_client(sessions, account_c);
    TestClient client_d = log_in_client(sessions, account_d);

    lobby.try_handle(client_c.id, account_c, "play");
    lobby.try_handle(client_d.id, account_d, "play");

    REQUIRE(sent.size() == 3);
    std::optional<LobbyReply> redirect_c = LobbyReply::from_line(sent[1].line);
    REQUIRE(redirect_c.has_value());
    CHECK(redirect_c->kind() == LobbyReply::Kind::redirect);
    CHECK(redirect_c->host() == "localhost");
    CHECK(redirect_c->port() == 9003);
    CHECK(sent[2].line == sent[1].line);

    std::optional<MatchHandoff> handoff = handoffs.find(*redirect_c->room_code());
    REQUIRE(handoff.has_value());
    CHECK(((handoff->white_account_id == account_c && handoff->black_account_id == account_d) ||
           (handoff->white_account_id == account_d && handoff->black_account_id == account_c)));

    CHECK(rooms.size() == 1);
    CHECK(sessions.find(client_c.id)->room_id == std::nullopt);
    CHECK(sessions.find(client_d.id)->room_id == std::nullopt);
}

TEST_CASE("this instance having room still matches locally even when a foreign instance is full") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, 1);
    LobbyCoordinator lobby(
        rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
            sent.push_back(SentReply{ id, line });
        });
    instances.report_heartbeat("shard-2", "localhost", 9003, 1);

    const int account_e = create_account(accounts, "erin");
    const int account_f = create_account(accounts, "frank");
    TestClient client_e = log_in_client(sessions, account_e);
    TestClient client_f = log_in_client(sessions, account_f);

    lobby.try_handle(client_e.id, account_e, "play");
    lobby.try_handle(client_f.id, account_f, "play");

    CHECK(rooms.size() == 1);
    REQUIRE(sessions.find(client_e.id)->room_id.has_value());
    CHECK(sessions.find(client_e.id)->room_id == sessions.find(client_f.id)->room_id);
}

TEST_CASE("watching an existing room is unaffected by a full instance") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    GameRoom& room = rooms.get_or_create("R1");
    room.add_member(999, Color::w, 42);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, 0);
    LobbyCoordinator lobby(
        rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
            sent.push_back(SentReply{ id, line });
        });

    TestClient client = open_client(sessions);

    lobby.try_handle(client.id, 7, "watch R1");

    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::watch_joined("R1", true, false).to_line());
}

}
