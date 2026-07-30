#include "ThirdParty/doctest.h"

#include <chrono>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#pragma warning(push, 0)
#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>
#pragma warning(pop)

#include "auth/AuthCommand.h"
#include "auth/AuthReply.h"
#include "protocol/Command.h"
#include "allocator/InMemoryInstanceDirectory.h"
#include "Constants.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "auth/InMemoryAccountStore.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "server/GameServer.h"
#include "protocol/GameSnapshotJson.h"
#include "lobby/LobbyCommand.h"
#include "lobby/LobbyReply.h"
#include "protocol/Parser.h"
#include "board/Position.h"
#include "WebSocketGameGateway.h"

namespace {

constexpr std::chrono::milliseconds kWaitTimeout{ 2000 };
constexpr std::chrono::milliseconds kPollInterval{ 5 };

template <typename Predicate>
bool wait_until(Predicate predicate) {
    auto deadline = std::chrono::steady_clock::now() + kWaitTimeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(kPollInterval);
    }
    return predicate();
}

using WsServer = websocketpp::server<websocketpp::config::asio>;

class TestServer {
public:
    TestServer() {
        server_.init_asio();
        server_.set_access_channels(websocketpp::log::alevel::none);
        server_.clear_access_channels(websocketpp::log::alevel::all);
        server_.set_error_channels(websocketpp::log::elevel::none);

        server_.set_open_handler([this](websocketpp::connection_hdl hdl) {
            std::lock_guard<std::mutex> lock(mutex_);
            connections_.insert(hdl);
        });
        server_.set_close_handler([this](websocketpp::connection_hdl hdl) {
            std::lock_guard<std::mutex> lock(mutex_);
            connections_.erase(hdl);
        });
        server_.set_message_handler([this](websocketpp::connection_hdl, WsServer::message_ptr msg) {
            std::lock_guard<std::mutex> lock(mutex_);
            frames_.push_back(msg->get_payload());
        });

        server_.listen(0);
        server_.start_accept();

        websocketpp::lib::asio::error_code ec;
        auto endpoint = server_.get_local_endpoint(ec);
        port_ = ec ? 0 : endpoint.port();

        io_thread_ = std::thread([this] { server_.run(); });
    }

    ~TestServer() {
        server_.get_io_service().post([this]() {
            websocketpp::lib::error_code ec;
            server_.stop_listening(ec);
            server_.stop();
        });
        if (io_thread_.joinable()) {
            io_thread_.join();
        }
    }

    uint16_t port() const { return port_; }

    size_t frame_count() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return frames_.size();
    }

    std::vector<std::string> frames() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return frames_;
    }

    void send(const std::string& payload) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const websocketpp::connection_hdl& hdl : connections_) {
            websocketpp::lib::error_code ec;
            server_.send(hdl, payload, websocketpp::frame::opcode::text, ec);
        }
    }

private:
    WsServer server_;
    std::thread io_thread_;
    uint16_t port_{ 0 };

    mutable std::mutex mutex_;
    std::vector<std::string> frames_;
    std::set<websocketpp::connection_hdl, std::owner_less<websocketpp::connection_hdl>> connections_;
};

uint16_t unused_port() {
    TestServer reserved;
    return reserved.port();
}

Board make_board() {
    return Parser::parse_board({
        "bR bN .",
        ".  .  .",
        "wR .  wN",
    });
}

const std::string kRoomId = "ROOM1";

void login_and_watch(WebSocketGameGateway& gateway, const std::string& username, const std::string& room_code) {
    gateway.send_auth(AuthCommand::register_account(username, "secret"));
    REQUIRE(wait_until([&] { return gateway.latest_auth_reply().has_value(); }));
    REQUIRE(gateway.latest_auth_reply()->kind() == AuthReply::Kind::ok);

    gateway.send_lobby(LobbyCommand::watch(room_code));
    REQUIRE(wait_until([&] { return gateway.latest_lobby_reply().has_value(); }));
    REQUIRE(gateway.latest_lobby_reply()->kind() == LobbyReply::Kind::watch_joined);
}

}

TEST_SUITE("WebSocketGameGateway") {

TEST_CASE("connecting to a running local test server results in is_connected becoming true within a bounded timeout") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());

    CHECK(wait_until([&] { return gateway.is_connected(); }));
}

TEST_CASE("constructing a gateway pointed at a port with nothing listening leaves is_connected false") {
    WebSocketGameGateway gateway("localhost", unused_port());

    CHECK_FALSE(wait_until([&] { return gateway.is_connected(); }));
    CHECK_FALSE(gateway.is_connected());
}

TEST_CASE("sending a click command delivers exactly one frame with the click payload") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    gateway.send(Command::click(3, 4));

    REQUIRE(wait_until([&] { return server.frame_count() >= 1; }));
    std::vector<std::string> frames = server.frames();
    REQUIRE(frames.size() == 1);
    CHECK(frames[0] == "click 3 4");
}

TEST_CASE("sending a jump command delivers exactly one frame with the jump payload") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    gateway.send(Command::jump(1, 2));

    REQUIRE(wait_until([&] { return server.frame_count() >= 1; }));
    std::vector<std::string> frames = server.frames();
    REQUIRE(frames.size() == 1);
    CHECK(frames[0] == "jump 1 2");
}

TEST_CASE("sending a deselect command delivers exactly one frame with the deselect payload") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    gateway.send(Command::deselect());

    REQUIRE(wait_until([&] { return server.frame_count() >= 1; }));
    std::vector<std::string> frames = server.frames();
    REQUIRE(frames.size() == 1);
    CHECK(frames[0] == "deselect");
}

TEST_CASE("reconnect drops the old connection and sends land on the new server instead") {
    TestServer server_a;
    TestServer server_b;
    WebSocketGameGateway gateway("localhost", server_a.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));
    gateway.send(Command::click(0, 0));
    REQUIRE(wait_until([&] { return server_a.frame_count() >= 1; }));

    gateway.reconnect("localhost", server_b.port());

    REQUIRE(wait_until([&] { return gateway.is_connected(); }));
    gateway.send(Command::click(1, 1));
    REQUIRE(wait_until([&] { return server_b.frame_count() >= 1; }));
    CHECK(server_b.frames()[0] == "click 1 1");
    CHECK(server_a.frame_count() == 1);
}

TEST_CASE("reconnect clears a cached snapshot and lobby reply from the old connection") {
    TestServer server_a;
    TestServer server_b;
    WebSocketGameGateway gateway("localhost", server_a.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));
    server_a.send("auth_ok 1 1200");
    REQUIRE(wait_until([&] { return gateway.latest_auth_reply().has_value(); }));

    gateway.reconnect("localhost", server_b.port());

    CHECK_FALSE(gateway.latest_auth_reply().has_value());
    CHECK_FALSE(gateway.latest_snapshot().has_value());
}

TEST_CASE("reconnecting to a port with nothing listening leaves is_connected false") {
    TestServer server_a;
    WebSocketGameGateway gateway("localhost", server_a.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    gateway.reconnect("localhost", unused_port());

    CHECK_FALSE(wait_until([&] { return gateway.is_connected(); }));
}

TEST_CASE("two sends are delivered as two separate frames in order") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    gateway.send(Command::click(0, 0));
    gateway.send(Command::jump(1, 1));

    REQUIRE(wait_until([&] { return server.frame_count() >= 2; }));
    std::vector<std::string> frames = server.frames();
    REQUIRE(frames.size() == 2);
    CHECK(frames[0] == "click 0 0");
    CHECK(frames[1] == "jump 1 1");
}

}

TEST_SUITE("WebSocketGameGateway::latest_snapshot") {

TEST_CASE("no snapshot has been received yet leaves latest_snapshot nullopt") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    CHECK_FALSE(gateway.latest_snapshot().has_value());
}

TEST_CASE("a valid broadcast from a real GameServer is reflected after one tick") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);
    server.apply_command(kRoomId, "print board");

    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));
    login_and_watch(gateway, "watcher", kRoomId);

    REQUIRE(wait_until([&] { return gateway.latest_snapshot().has_value(); }));

    std::optional<GameSnapshot> snapshot = gateway.latest_snapshot();
    REQUIRE(snapshot.has_value());
    CHECK(snapshot->board_width == 3);
    CHECK(snapshot->board_height == 3);
    CHECK(snapshot->pieces.size() == 4);

    server.stop();
}

TEST_CASE("a second, later broadcast overwrites the first rather than accumulating") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);
    server.apply_command(kRoomId, "print board");

    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));
    login_and_watch(gateway, "watcher", kRoomId);

    REQUIRE(wait_until([&] { return gateway.latest_snapshot().has_value(); }));

    server.apply_command(kRoomId, "click 0 2");

    REQUIRE(wait_until([&] { return gateway.latest_snapshot()->selected_w == Position{ 0, 2 }; }));

    server.stop();
}

TEST_CASE("a malformed frame does not crash the gateway and does not clobber a previously stored good snapshot") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    GameSnapshot good_snapshot{ 3, 3, {}, false };
    server.send(nlohmann::json(good_snapshot).dump());
    REQUIRE(wait_until([&] { return gateway.latest_snapshot().has_value(); }));

    server.send("not json");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    std::optional<GameSnapshot> snapshot = gateway.latest_snapshot();
    REQUIRE(snapshot.has_value());
    CHECK(snapshot->board_width == 3);
    CHECK(snapshot->board_height == 3);
    CHECK(snapshot->pieces.empty());
}

}

TEST_SUITE("WebSocketGameGateway::send_auth") {

TEST_CASE("sending a login auth command delivers exactly one frame with the login payload") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    gateway.send_auth(AuthCommand::login("brachi", "secret"));

    REQUIRE(wait_until([&] { return server.frame_count() >= 1; }));
    std::vector<std::string> frames = server.frames();
    REQUIRE(frames.size() == 1);
    CHECK(frames[0] == "login brachi secret");
}

TEST_CASE("sending a register auth command delivers exactly one frame with the register payload") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    gateway.send_auth(AuthCommand::register_account("newuser", "pw123"));

    REQUIRE(wait_until([&] { return server.frame_count() >= 1; }));
    std::vector<std::string> frames = server.frames();
    REQUIRE(frames.size() == 1);
    CHECK(frames[0] == "register newuser pw123");
}

}

TEST_SUITE("WebSocketGameGateway::latest_auth_reply") {

TEST_CASE("no auth reply has been received yet leaves latest_auth_reply nullopt") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    CHECK_FALSE(gateway.latest_auth_reply().has_value());
}

TEST_CASE("an auth_ok frame is reflected in latest_auth_reply without being misparsed as a snapshot") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    server.send("auth_ok 7 1500");
    REQUIRE(wait_until([&] { return gateway.latest_auth_reply().has_value(); }));

    std::optional<AuthReply> reply = gateway.latest_auth_reply();
    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::ok);
    CHECK(reply->account_id() == 7);
    CHECK(reply->rating() == 1500);
    CHECK_FALSE(gateway.latest_snapshot().has_value());
}

TEST_CASE("an auth_fail frame is reflected in latest_auth_reply") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    server.send("auth_fail bad_credentials");
    REQUIRE(wait_until([&] { return gateway.latest_auth_reply().has_value(); }));

    std::optional<AuthReply> reply = gateway.latest_auth_reply();
    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::fail);
    CHECK(reply->reason() == AuthReply::Reason::bad_credentials);
}

TEST_CASE("a snapshot broadcast is reflected in latest_snapshot without being misparsed as an auth reply") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    GameSnapshot good_snapshot{ 3, 3, {}, false };
    server.send(nlohmann::json(good_snapshot).dump());
    REQUIRE(wait_until([&] { return gateway.latest_snapshot().has_value(); }));

    CHECK_FALSE(gateway.latest_auth_reply().has_value());
}

TEST_CASE("a later auth_ok frame overwrites an earlier auth_fail rather than accumulating") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    server.send("auth_fail bad_credentials");
    REQUIRE(wait_until([&] { return gateway.latest_auth_reply().has_value(); }));

    server.send("auth_ok 3 1200");
    REQUIRE(wait_until([&] { return gateway.latest_auth_reply()->kind() == AuthReply::Kind::ok; }));

    std::optional<AuthReply> reply = gateway.latest_auth_reply();
    REQUIRE(reply.has_value());
    CHECK(reply->account_id() == 3);
    CHECK(reply->rating() == 1200);
}

TEST_CASE("a malformed frame after a good auth reply does not crash and does not clobber it") {
    TestServer server;
    WebSocketGameGateway gateway("localhost", server.port());
    REQUIRE(wait_until([&] { return gateway.is_connected(); }));

    server.send("auth_ok 7 1500");
    REQUIRE(wait_until([&] { return gateway.latest_auth_reply().has_value(); }));

    server.send("not json");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    std::optional<AuthReply> reply = gateway.latest_auth_reply();
    REQUIRE(reply.has_value());
    CHECK(reply->account_id() == 7);
    CHECK(reply->rating() == 1500);
    CHECK_FALSE(gateway.latest_snapshot().has_value());
}

}
