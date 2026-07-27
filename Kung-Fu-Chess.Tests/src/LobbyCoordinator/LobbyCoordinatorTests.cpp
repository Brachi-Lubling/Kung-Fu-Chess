#include "ThirdParty/doctest.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Constants.h"
#include "lobby/LobbyCoordinator.h"
#include "lobby/LobbyReply.h"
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
    websocketpp::connection_hdl hdl;
    std::string line;
};

bool same_hdl(websocketpp::connection_hdl a, websocketpp::connection_hdl b) {
    return !a.owner_before(b) && !b.owner_before(a);
}

}

TEST_SUITE("LobbyCoordinator::try_handle / play") {

TEST_CASE("a lone play request gets exactly one searching reply and stays roomless") {
    RoomRegistry rooms(1, make_board);
    ConnectionRegistry connections;
    std::vector<SentReply> sent;
    LobbyCoordinator lobby(rooms, connections, [&sent](websocketpp::connection_hdl hdl, const std::string& line) {
        sent.push_back(SentReply{ hdl, line });
    });

    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    connections.open(hdl);
    connections.set_account_id(hdl, 1);

    bool handled = lobby.try_handle(hdl, 1, "play");

    CHECK(handled);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::searching().to_line());
    CHECK(connections.find(hdl)->session.room_id == std::nullopt);
}

TEST_CASE("two play requests from different accounts get matched into the same room with opposite colors") {
    RoomRegistry rooms(1, make_board);
    ConnectionRegistry connections;
    std::vector<SentReply> sent;
    LobbyCoordinator lobby(rooms, connections, [&sent](websocketpp::connection_hdl hdl, const std::string& line) {
        sent.push_back(SentReply{ hdl, line });
    });

    auto anchor_a = std::make_shared<int>();
    websocketpp::connection_hdl hdl_a(anchor_a);
    connections.open(hdl_a);
    connections.set_account_id(hdl_a, 1);

    auto anchor_b = std::make_shared<int>();
    websocketpp::connection_hdl hdl_b(anchor_b);
    connections.open(hdl_b);
    connections.set_account_id(hdl_b, 2);

    lobby.try_handle(hdl_a, 1, "play");
    lobby.try_handle(hdl_b, 2, "play");

    REQUIRE(sent.size() == 3);
    CHECK(sent[0].line == LobbyReply::searching().to_line());

    size_t index_b = static_cast<size_t>(
        std::find_if(sent.begin(), sent.end(), [&](const SentReply& s) { return same_hdl(s.hdl, hdl_b); }) -
        sent.begin());
    size_t index_a_matched = static_cast<size_t>(
        std::find_if(sent.begin() + 1, sent.end(), [&](const SentReply& s) { return same_hdl(s.hdl, hdl_a); }) -
        sent.begin());
    CHECK(index_b < index_a_matched);

    std::optional<ConnectionRegistry::Connection> conn_a = connections.find(hdl_a);
    std::optional<ConnectionRegistry::Connection> conn_b = connections.find(hdl_b);
    REQUIRE(conn_a->session.room_id.has_value());
    REQUIRE(conn_b->session.room_id.has_value());
    CHECK(conn_a->session.room_id == conn_b->session.room_id);

    GameRoom* room = rooms.find(*conn_a->session.room_id);
    REQUIRE(room != nullptr);
    std::vector<Member> members = room->members();
    REQUIRE(members.size() == 2);

    std::optional<Member> member_a;
    std::optional<Member> member_b;
    for (const Member& member : members) {
        if (member.id == conn_a->id) {
            member_a = member;
        } else if (member.id == conn_b->id) {
            member_b = member;
        }
    }
    REQUIRE(member_a.has_value());
    REQUIRE(member_b.has_value());
    CHECK(member_a->color == Color::w);
    CHECK(member_a->account_id == 1);
    CHECK(member_b->color == Color::b);
    CHECK(member_b->account_id == 2);
}

TEST_CASE("a non-lobby line returns false and sends nothing") {
    RoomRegistry rooms(1, make_board);
    ConnectionRegistry connections;
    std::vector<SentReply> sent;
    LobbyCoordinator lobby(rooms, connections, [&sent](websocketpp::connection_hdl hdl, const std::string& line) {
        sent.push_back(SentReply{ hdl, line });
    });

    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    connections.open(hdl);
    connections.set_account_id(hdl, 1);

    bool handled = lobby.try_handle(hdl, 1, "click 0 2");

    CHECK_FALSE(handled);
    CHECK(sent.empty());
}

}

TEST_SUITE("LobbyCoordinator::try_handle / watch") {

TEST_CASE("watching a nonexistent room code gets watch_fail and leaves the connection roomless") {
    RoomRegistry rooms(1, make_board);
    ConnectionRegistry connections;
    std::vector<SentReply> sent;
    LobbyCoordinator lobby(rooms, connections, [&sent](websocketpp::connection_hdl hdl, const std::string& line) {
        sent.push_back(SentReply{ hdl, line });
    });

    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    connections.open(hdl);

    bool handled = lobby.try_handle(hdl, 1, "watch NOPE01");

    CHECK(handled);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::watch_fail(LobbyReply::WatchFailure::room_not_found).to_line());
    CHECK(connections.find(hdl)->session.room_id == std::nullopt);
}

TEST_CASE("watching a pre-created room joins as a spectator and reports accurate seat occupancy") {
    RoomRegistry rooms(1, make_board);
    GameRoom& room = rooms.get_or_create("R1");
    room.add_member(999, Color::w, 42);

    ConnectionRegistry connections;
    std::vector<SentReply> sent;
    LobbyCoordinator lobby(rooms, connections, [&sent](websocketpp::connection_hdl hdl, const std::string& line) {
        sent.push_back(SentReply{ hdl, line });
    });

    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    connections.open(hdl);

    bool handled = lobby.try_handle(hdl, 7, "watch R1");

    CHECK(handled);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::watch_joined("R1", true, false).to_line());
    CHECK(connections.find(hdl)->session.room_id == "R1");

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
    RoomRegistry rooms(1, make_board);
    GameRoom& room = rooms.get_or_create("R1");
    room.add_member(999, Color::w, 42);
    room.disconnect_member(999);

    ConnectionRegistry connections;
    std::vector<SentReply> sent;
    LobbyCoordinator lobby(rooms, connections, [&sent](websocketpp::connection_hdl hdl, const std::string& line) {
        sent.push_back(SentReply{ hdl, line });
    });

    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    connections.open(hdl);

    bool handled = lobby.try_handle(hdl, 42, "watch R1");

    CHECK(handled);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].line == LobbyReply::matched("R1", Color::w).to_line());
    CHECK(connections.find(hdl)->session.room_id == "R1");

    ConnectionId new_id = connections.find(hdl)->id;
    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 1);
    CHECK(members[0].id == new_id);
    CHECK(members[0].color == Color::w);
    CHECK(members[0].account_id == 42);
}

}

TEST_SUITE("LobbyCoordinator::tick") {

TEST_CASE("a solo waiter times out after exactly kMatchmakingTimeoutSeconds worth of ticking") {
    RoomRegistry rooms(1, make_board);
    ConnectionRegistry connections;
    std::vector<SentReply> sent;
    LobbyCoordinator lobby(rooms, connections, [&sent](websocketpp::connection_hdl hdl, const std::string& line) {
        sent.push_back(SentReply{ hdl, line });
    });

    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    connections.open(hdl);
    connections.set_account_id(hdl, 1);
    lobby.try_handle(hdl, 1, "play");

    lobby.tick(static_cast<int>(constants::kMatchmakingTimeoutSeconds * 1000LL));

    REQUIRE(sent.size() == 2);
    CHECK(sent[1].line == LobbyReply::timeout().to_line());
}

TEST_CASE("one millisecond short of the timeout does not time out") {
    RoomRegistry rooms(1, make_board);
    ConnectionRegistry connections;
    std::vector<SentReply> sent;
    LobbyCoordinator lobby(rooms, connections, [&sent](websocketpp::connection_hdl hdl, const std::string& line) {
        sent.push_back(SentReply{ hdl, line });
    });

    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    connections.open(hdl);
    connections.set_account_id(hdl, 1);
    lobby.try_handle(hdl, 1, "play");

    lobby.tick(static_cast<int>(constants::kMatchmakingTimeoutSeconds * 1000LL - 1));

    CHECK(sent.size() == 1);
}

TEST_CASE("a waiter who gets matched before timing out never receives a timeout reply") {
    RoomRegistry rooms(1, make_board);
    ConnectionRegistry connections;
    std::vector<SentReply> sent;
    LobbyCoordinator lobby(rooms, connections, [&sent](websocketpp::connection_hdl hdl, const std::string& line) {
        sent.push_back(SentReply{ hdl, line });
    });

    auto anchor_a = std::make_shared<int>();
    websocketpp::connection_hdl hdl_a(anchor_a);
    connections.open(hdl_a);
    connections.set_account_id(hdl_a, 1);
    auto anchor_b = std::make_shared<int>();
    websocketpp::connection_hdl hdl_b(anchor_b);
    connections.open(hdl_b);
    connections.set_account_id(hdl_b, 2);

    lobby.try_handle(hdl_a, 1, "play");
    lobby.try_handle(hdl_b, 2, "play");

    lobby.tick(static_cast<int>(constants::kMatchmakingTimeoutSeconds * 1000LL * 2));

    for (const SentReply& reply : sent) {
        CHECK(reply.line != LobbyReply::timeout().to_line());
    }
}

}
