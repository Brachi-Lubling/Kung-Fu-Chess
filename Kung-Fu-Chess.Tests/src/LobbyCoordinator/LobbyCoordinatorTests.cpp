#include "ThirdParty/doctest.h"

#include <algorithm>
#include <atomic>
#include <optional>
#include <string>
#include <vector>

#include "Constants.h"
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

int create_account_with_rating(AccountStore& accounts, const std::string& username, int rating) {
    const int account_id = create_account(accounts, username);
    accounts.apply_rating_delta(account_id, rating - constants::kStartingRating);
    return account_id;
}

}

TEST_SUITE("LobbyCoordinator::try_handle / play") {

TEST_CASE("a lone play request gets exactly one searching reply and stays roomless") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    const int account_id = create_account(accounts, "alice");
    TestClient client = log_in_client(sessions, account_id);

    bool handled = lobby.try_handle(client.id, account_id, "play");

    CHECK(handled);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::searching().to_line());
    CHECK(sessions.find(client.id)->room_id == std::nullopt);
}

TEST_CASE("two in-band play requests from different accounts get matched into the same room with opposite colors") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    const int account_a = create_account_with_rating(accounts, "alice", 1200);
    const int account_b = create_account_with_rating(accounts, "bob", 1250);

    TestClient client_a = log_in_client(sessions, account_a);
    TestClient client_b = log_in_client(sessions, account_b);

    lobby.try_handle(client_a.id, account_a, "play");
    lobby.try_handle(client_b.id, account_b, "play");

    REQUIRE(sent.size() == 3);
    CHECK(sent[0].line == LobbyReply::searching().to_line());

    size_t index_b = static_cast<size_t>(
        std::find_if(sent.begin(), sent.end(), [&](const SentReply& s) { return s.id == client_b.id; }) -
        sent.begin());
    size_t index_a_matched = static_cast<size_t>(
        std::find_if(sent.begin() + 1, sent.end(), [&](const SentReply& s) { return s.id == client_a.id; }) -
        sent.begin());
    CHECK(index_b < index_a_matched);

    std::optional<Session> conn_a = sessions.find(client_a.id);
    std::optional<Session> conn_b = sessions.find(client_b.id);
    REQUIRE(conn_a->room_id.has_value());
    REQUIRE(conn_b->room_id.has_value());
    CHECK(conn_a->room_id == conn_b->room_id);

    GameRoom* room = rooms.find(*conn_a->room_id);
    REQUIRE(room != nullptr);
    std::vector<Member> members = room->members();
    REQUIRE(members.size() == 2);

    std::optional<Member> member_a;
    std::optional<Member> member_b;
    for (const Member& member : members) {
        if (member.id == client_a.id) {
            member_a = member;
        } else if (member.id == client_b.id) {
            member_b = member;
        }
    }
    REQUIRE(member_a.has_value());
    REQUIRE(member_b.has_value());
    CHECK(member_a->color == Color::w);
    CHECK(member_a->account_id == account_a);
    CHECK(member_b->color == Color::b);
    CHECK(member_b->account_id == account_b);
}

TEST_CASE("two far-apart-rating accounts both only ever get searching, never matched") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    const int account_a = create_account_with_rating(accounts, "alice", 1200);
    const int account_b = create_account_with_rating(accounts, "bob", 1800);

    TestClient client_a = log_in_client(sessions, account_a);
    TestClient client_b = log_in_client(sessions, account_b);

    lobby.try_handle(client_a.id, account_a, "play");
    lobby.try_handle(client_b.id, account_b, "play");

    REQUIRE(sent.size() == 2);
    CHECK(sent[0].line == LobbyReply::searching().to_line());
    CHECK(sent[1].line == LobbyReply::searching().to_line());
    CHECK(sessions.find(client_a.id)->room_id == std::nullopt);
    CHECK(sessions.find(client_b.id)->room_id == std::nullopt);
}

TEST_CASE("a newcomer matches the oldest in-band waiter, leaving an out-of-band waiter untouched") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    const int account_a = create_account_with_rating(accounts, "alice", 1200);
    const int account_b = create_account_with_rating(accounts, "bob", 2000);
    const int account_c = create_account_with_rating(accounts, "carl", 1210);

    TestClient client_a = log_in_client(sessions, account_a);
    TestClient client_b = log_in_client(sessions, account_b);
    TestClient client_c = log_in_client(sessions, account_c);

    lobby.try_handle(client_a.id, account_a, "play");
    lobby.try_handle(client_b.id, account_b, "play");
    lobby.try_handle(client_c.id, account_c, "play");

    bool b_ever_matched = std::any_of(sent.begin(), sent.end(), [&](const SentReply& s) {
        return s.id == client_b.id && s.line != LobbyReply::searching().to_line();
    });
    CHECK_FALSE(b_ever_matched);

    std::optional<Session> conn_a = sessions.find(client_a.id);
    std::optional<Session> conn_b = sessions.find(client_b.id);
    std::optional<Session> conn_c = sessions.find(client_c.id);
    REQUIRE(conn_a->room_id.has_value());
    REQUIRE(conn_c->room_id.has_value());
    CHECK(conn_a->room_id == conn_c->room_id);
    CHECK(conn_b->room_id == std::nullopt);
}

TEST_CASE("a non-lobby line returns false and sends nothing") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    const int account_id = create_account(accounts, "alice");
    TestClient client = log_in_client(sessions, account_id);

    bool handled = lobby.try_handle(client.id, account_id, "click 0 2");

    CHECK_FALSE(handled);
    CHECK(sent.empty());
}

}

TEST_SUITE("LobbyCoordinator::try_handle / watch") {

TEST_CASE("watching a nonexistent room code gets watch_fail and leaves the connection roomless") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    TestClient client = open_client(sessions);

    bool handled = lobby.try_handle(client.id, 1, "watch NOPE01");

    CHECK(handled);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::watch_fail(LobbyReply::WatchFailure::room_not_found).to_line());
    CHECK(sessions.find(client.id)->room_id == std::nullopt);
}

TEST_CASE("watching a pre-created room joins as a spectator and reports accurate seat occupancy") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    GameRoom& room = rooms.get_or_create("R1");
    room.add_member(999, Color::w, 42);

    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    TestClient client = open_client(sessions);

    bool handled = lobby.try_handle(client.id, 7, "watch R1");

    CHECK(handled);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::watch_joined("R1", true, false).to_line());
    CHECK(sessions.find(client.id)->room_id == "R1");

    std::optional<Member> spectator;
    for (const Member& member : room.members()) {
        if (member.account_id == 7) {
            spectator = member;
        }
    }
    REQUIRE(spectator.has_value());
    CHECK(spectator->color == std::nullopt);
}

TEST_CASE("watch reconnects a disconnected seated account to their original seat instead of spectating") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    GameRoom& room = rooms.get_or_create("R1");
    room.add_member(999, Color::w, 42);
    room.disconnect_member(999);

    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    TestClient client = open_client(sessions);

    bool handled = lobby.try_handle(client.id, 42, "watch R1");

    CHECK(handled);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::matched("R1", Color::w).to_line());
    CHECK(sessions.find(client.id)->room_id == "R1");

    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 1);
    CHECK(members[0].id == client.id);
    CHECK(members[0].color == Color::w);
    CHECK(members[0].account_id == 42);
}

}

TEST_SUITE("LobbyCoordinator::tick") {

TEST_CASE("a solo waiter times out after exactly kMatchmakingTimeoutSeconds worth of ticking") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    const int account_id = create_account(accounts, "alice");
    TestClient client = log_in_client(sessions, account_id);
    lobby.try_handle(client.id, account_id, "play");

    lobby.tick(static_cast<int>(constants::kMatchmakingTimeoutSeconds * 1000LL));

    REQUIRE(sent.size() == 2);
    CHECK(sent[1].line == LobbyReply::timeout().to_line());
}

TEST_CASE("one millisecond short of the timeout does not time out") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    const int account_id = create_account(accounts, "alice");
    TestClient client = log_in_client(sessions, account_id);
    lobby.try_handle(client.id, account_id, "play");

    lobby.tick(static_cast<int>(constants::kMatchmakingTimeoutSeconds * 1000LL - 1));

    CHECK(sent.size() == 1);
}

TEST_CASE("a waiter who gets matched before timing out never receives a timeout reply") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    const int account_a = create_account(accounts, "alice");
    TestClient client_a = log_in_client(sessions, account_a);
    const int account_b = create_account(accounts, "bob");
    TestClient client_b = log_in_client(sessions, account_b);

    lobby.try_handle(client_a.id, account_a, "play");
    lobby.try_handle(client_b.id, account_b, "play");

    lobby.tick(static_cast<int>(constants::kMatchmakingTimeoutSeconds * 1000LL * 2));

    for (const SentReply& reply : sent) {
        CHECK(reply.line != LobbyReply::timeout().to_line());
    }
}

TEST_CASE("two out-of-band waiters time out independently, the earlier deadline firing first") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    const int account_a = create_account_with_rating(accounts, "alice", 1200);
    TestClient client_a = log_in_client(sessions, account_a);
    lobby.try_handle(client_a.id, account_a, "play");

    lobby.tick(static_cast<int>(constants::kMatchmakingTimeoutSeconds * 1000LL / 2));

    const int account_b = create_account_with_rating(accounts, "bob", 1800);
    TestClient client_b = log_in_client(sessions, account_b);
    lobby.try_handle(client_b.id, account_b, "play");

    lobby.tick(static_cast<int>(constants::kMatchmakingTimeoutSeconds * 1000LL / 2));

    bool a_timed_out = std::any_of(sent.begin(), sent.end(), [&](const SentReply& s) {
        return s.id == client_a.id && s.line == LobbyReply::timeout().to_line();
    });
    bool b_timed_out = std::any_of(sent.begin(), sent.end(), [&](const SentReply& s) {
        return s.id == client_b.id && s.line == LobbyReply::timeout().to_line();
    });
    CHECK(a_timed_out);
    CHECK_FALSE(b_timed_out);
}

TEST_CASE("a timed-out account is fully removed from tracking, a later fresh play starts a clean wait") {
    InMemoryAccountStore accounts;
    RoomRegistry rooms(1, make_board);
    SessionStore sessions;
    std::vector<SentReply> sent;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    LobbyCoordinator lobby(rooms, sessions, accounts, instances, handoffs, matchmaker, [&sent](ConnectionId id, const std::string& line) {
        sent.push_back(SentReply{ id, line });
    });

    const int account_id = create_account(accounts, "alice");
    TestClient client = log_in_client(sessions, account_id);

    lobby.try_handle(client.id, account_id, "play");
    lobby.tick(static_cast<int>(constants::kMatchmakingTimeoutSeconds * 1000LL));

    REQUIRE(sent.size() == 2);
    CHECK(sent[1].line == LobbyReply::timeout().to_line());

    lobby.try_handle(client.id, account_id, "play");

    REQUIRE(sent.size() == 3);
    CHECK(sent[2].line == LobbyReply::searching().to_line());

    lobby.tick(static_cast<int>(constants::kMatchmakingTimeoutSeconds * 1000LL - 1));
    CHECK(sent.size() == 3);

    lobby.tick(1);

    REQUIRE(sent.size() == 4);
    CHECK(sent[3].line == LobbyReply::timeout().to_line());
}

}
