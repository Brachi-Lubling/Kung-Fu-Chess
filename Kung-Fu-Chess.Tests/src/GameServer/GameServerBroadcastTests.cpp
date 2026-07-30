#include "ThirdParty/doctest.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#pragma warning(push, 0)
#include <websocketpp/client.hpp>
#include <websocketpp/config/asio_no_tls_client.hpp>
#pragma warning(pop)

#include "auth/AuthCommand.h"
#include "auth/AuthReply.h"
#include "Constants.h"
#include "allocator/InMemoryInstanceDirectory.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "auth/InMemoryAccountStore.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "server/GameServer.h"
#include "lobby/LobbyCommand.h"
#include "lobby/LobbyReply.h"
#include "protocol/Parser.h"
#include "board/Position.h"

namespace {

const std::string kRoomId = "ROOM1";

Board make_board() {
    return Parser::parse_board({
        "bR bN .",
        ".  .  .",
        "wR .  wN",
    });
}

std::optional<PieceSnapshot> find_piece(const GameSnapshot& snap, Color color, PieceType type) {
    for (const PieceSnapshot& piece : snap.pieces) {
        if (piece.color == color && piece.type == type) {
            return piece;
        }
    }
    return std::nullopt;
}

using WsClient = websocketpp::client<websocketpp::config::asio_client>;

constexpr std::chrono::milliseconds kWaitTimeout{ 2000 };

template <typename Predicate>
bool wait_until(std::chrono::milliseconds timeout, Predicate predicate) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    do {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    } while (std::chrono::steady_clock::now() < deadline);
    return false;
}

class TestClient {
public:
    explicit TestClient(uint16_t port) {
        client_.init_asio();
        client_.set_access_channels(websocketpp::log::alevel::none);
        client_.clear_access_channels(websocketpp::log::alevel::all);
        client_.set_error_channels(websocketpp::log::elevel::none);

        client_.set_open_handler([this](websocketpp::connection_hdl) {
            std::lock_guard<std::mutex> lock(mutex_);
            connected_ = true;
            cv_.notify_all();
        });
        client_.set_message_handler([this](websocketpp::connection_hdl, WsClient::message_ptr msg) {
            std::lock_guard<std::mutex> lock(mutex_);
            messages_.push_back(msg->get_payload());
            cv_.notify_all();
        });

        websocketpp::lib::error_code ec;
        WsClient::connection_ptr con = client_.get_connection("ws://localhost:" + std::to_string(port), ec);
        REQUIRE_FALSE(ec);
        hdl_ = con->get_handle();
        client_.connect(con);
        io_thread_ = std::thread([this] { client_.run(); });

        std::unique_lock<std::mutex> lock(mutex_);
        REQUIRE(cv_.wait_for(lock, kWaitTimeout, [this] { return connected_; }));
    }

    ~TestClient() {
        close();
    }

    bool wait_for_messages(size_t count, std::chrono::milliseconds timeout) {
        std::unique_lock<std::mutex> lock(mutex_);
        return cv_.wait_for(lock, timeout, [this, count] { return messages_.size() >= count; });
    }

    std::string last_message() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return messages_.back();
    }

    size_t message_count() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return messages_.size();
    }

    std::optional<AuthReply> wait_for_auth_reply(size_t from, std::chrono::milliseconds timeout) {
        return wait_for_matching<AuthReply>(from, timeout, &AuthReply::from_line);
    }

    std::optional<LobbyReply> wait_for_lobby_reply(size_t from, std::chrono::milliseconds timeout) {
        return wait_for_matching<LobbyReply>(from, timeout, &LobbyReply::from_line);
    }

    std::optional<nlohmann::json> wait_for_broadcast(size_t from, std::chrono::milliseconds timeout) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        do {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                for (size_t i = from; i < messages_.size(); ++i) {
                    if (nlohmann::json::accept(messages_[i])) {
                        return nlohmann::json::parse(messages_[i]);
                    }
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        } while (std::chrono::steady_clock::now() < deadline);
        return std::nullopt;
    }

    void send(const std::string& payload) {
        websocketpp::lib::error_code ec;
        client_.send(hdl_, payload, websocketpp::frame::opcode::text, ec);
        REQUIRE_FALSE(ec);
    }

    void close() {
        if (closed_.exchange(true)) {
            return;
        }
        client_.get_io_service().post([this]() {
            websocketpp::lib::error_code ec;
            client_.close(hdl_, websocketpp::close::status::normal, "", ec);
            client_.stop();
        });
        if (io_thread_.joinable()) {
            io_thread_.join();
        }
    }

private:
    template <typename Reply>
    std::optional<Reply> wait_for_matching(size_t from, std::chrono::milliseconds timeout,
                                            std::optional<Reply> (*from_line)(const std::string&)) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        do {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                for (size_t i = from; i < messages_.size(); ++i) {
                    std::optional<Reply> reply = from_line(messages_[i]);
                    if (reply) {
                        return reply;
                    }
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        } while (std::chrono::steady_clock::now() < deadline);
        return std::nullopt;
    }

    WsClient client_;
    websocketpp::connection_hdl hdl_;
    std::thread io_thread_;
    std::atomic<bool> closed_{ false };

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    bool connected_ = false;
    std::vector<std::string> messages_;
};

void register_and_login(TestClient& client, const std::string& username) {
    const size_t before = client.message_count();
    client.send(AuthCommand::register_account(username, "secret").to_line());
    std::optional<AuthReply> reply = client.wait_for_auth_reply(before, kWaitTimeout);
    REQUIRE(reply.has_value());
    REQUIRE(reply->kind() == AuthReply::Kind::ok);
}

void login_and_watch(TestClient& client, const std::string& username, const std::string& room_code) {
    register_and_login(client, username);
    const size_t before = client.message_count();
    client.send(LobbyCommand::watch(room_code).to_line());
    std::optional<LobbyReply> reply = client.wait_for_lobby_reply(before, kWaitTimeout);
    REQUIRE(reply.has_value());
    REQUIRE(reply->kind() == LobbyReply::Kind::watch_joined);
}

std::string login_and_play_pair(TestClient& white, const std::string& white_username, TestClient& black,
                                 const std::string& black_username) {
    register_and_login(white, white_username);
    const size_t white_before = white.message_count();
    white.send(LobbyCommand::play().to_line());
    std::optional<LobbyReply> searching = white.wait_for_lobby_reply(white_before, kWaitTimeout);
    REQUIRE(searching.has_value());
    REQUIRE(searching->kind() == LobbyReply::Kind::searching);

    register_and_login(black, black_username);
    black.send(LobbyCommand::play().to_line());
    std::optional<LobbyReply> black_matched = black.wait_for_lobby_reply(0, kWaitTimeout);
    REQUIRE(black_matched.has_value());
    REQUIRE(black_matched->kind() == LobbyReply::Kind::matched);

    std::optional<LobbyReply> white_matched = white.wait_for_lobby_reply(white_before + 1, kWaitTimeout);
    REQUIRE(white_matched.has_value());
    REQUIRE(white_matched->kind() == LobbyReply::Kind::matched);

    REQUIRE(white_matched->room_code() == black_matched->room_code());
    REQUIRE(white_matched->color() == Color::w);
    REQUIRE(black_matched->color() == Color::b);

    return *white_matched->room_code();
}

}

TEST_SUITE("GameServer::broadcast") {

TEST_CASE("a connected client receives a JSON broadcast after start") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);
    server.apply_command(kRoomId, "print board");

    TestClient client(server.port());
    login_and_watch(client, "player", kRoomId);

    std::optional<nlohmann::json> json = client.wait_for_broadcast(0, kWaitTimeout);
    REQUIRE(json.has_value());
    CHECK((*json)["board_width"] == 3);
    CHECK((*json)["board_height"] == 3);
    CHECK((*json)["pieces"].size() == 4);

    client.close();
    server.stop();
}

TEST_CASE("two independently connected clients in the same room both receive the same broadcast content") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);
    server.apply_command(kRoomId, "print board");

    TestClient client_a(server.port());
    TestClient client_b(server.port());
    login_and_watch(client_a, "watcherA", kRoomId);
    login_and_watch(client_b, "watcherB", kRoomId);

    std::optional<nlohmann::json> json_a = client_a.wait_for_broadcast(0, kWaitTimeout);
    std::optional<nlohmann::json> json_b = client_b.wait_for_broadcast(0, kWaitTimeout);
    REQUIRE(json_a.has_value());
    REQUIRE(json_b.has_value());

    CHECK(*json_a == *json_b);

    client_a.close();
    client_b.close();
    server.stop();
}

TEST_CASE("a client that disconnects mid-session is dropped without affecting the other client's future broadcasts") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);
    server.apply_command(kRoomId, "print board");

    TestClient client_a(server.port());
    TestClient client_b(server.port());
    login_and_watch(client_a, "watcherA", kRoomId);
    login_and_watch(client_b, "watcherB", kRoomId);
    const size_t before = client_b.message_count();

    client_a.close();

    REQUIRE(client_b.wait_for_messages(before + 5, kWaitTimeout));

    client_b.close();
    server.stop();
}

TEST_CASE("two independently matched game pairs get independent games") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient white_a(server.port());
    TestClient black_a(server.port());
    const std::string room_a = login_and_play_pair(white_a, "whiteA", black_a, "blackA");

    TestClient white_b(server.port());
    TestClient black_b(server.port());
    const std::string room_b = login_and_play_pair(white_b, "whiteB", black_b, "blackB");

    REQUIRE(room_a != room_b);

    white_a.send("click 0 2");

    REQUIRE(wait_until(kWaitTimeout, [&server, &room_a] {
        std::optional<GameSnapshot> snap = server.snapshot(room_a);
        return snap.has_value() && snap->selected_w == Position{ 0, 2 };
    }));
    CHECK(server.snapshot(room_b)->selected_w == std::nullopt);

    white_a.close();
    black_a.close();
    white_b.close();
    black_b.close();
    server.stop();
}

}

TEST_SUITE("GameServer::message_handler") {

TEST_CASE("a valid command line sent from a matched client is applied to the server") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient client(server.port());
    TestClient opponent(server.port());
    const std::string room_id = login_and_play_pair(client, "player", opponent, "opponent");

    client.send("click 0 2");

    REQUIRE(wait_until(kWaitTimeout, [&server, &room_id] {
        std::optional<GameSnapshot> snap = server.snapshot(room_id);
        return snap.has_value() && snap->selected_w == Position{ 0, 2 };
    }));

    client.close();
    opponent.close();
    server.stop();
}

TEST_CASE("a malformed command line sent from a connected client does not crash the server or change its snapshot") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);
    server.apply_command(kRoomId, "print board");

    TestClient client(server.port());
    login_and_watch(client, "watcher", kRoomId);
    const size_t before = client.message_count();

    client.send("not a real command");

    REQUIRE(client.wait_for_messages(before + 3, kWaitTimeout));
    CHECK(server.snapshot(kRoomId)->selected_w == std::nullopt);

    client.close();
    server.stop();
}

}

TEST_SUITE("GameServer::color enforcement") {

TEST_CASE("the earlier-arriving matched client can select and move a white piece; the later one can select and move a black piece") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient client_a(server.port());
    TestClient client_b(server.port());
    const std::string room_id = login_and_play_pair(client_a, "playerA", client_b, "playerB");

    client_a.send("click 0 2");
    REQUIRE(wait_until(kWaitTimeout, [&server, &room_id] {
        std::optional<GameSnapshot> snap = server.snapshot(room_id);
        return snap.has_value() && snap->selected_w == Position{ 0, 2 };
    }));
    client_a.send("click 1 2");

    client_b.send("click 0 0");
    REQUIRE(wait_until(kWaitTimeout, [&server, &room_id] {
        std::optional<GameSnapshot> snap = server.snapshot(room_id);
        return snap.has_value() && snap->selected_b == Position{ 0, 0 };
    }));
    client_b.send("click 0 1");

    REQUIRE(wait_until(kWaitTimeout, [&server, &room_id] {
        std::optional<PieceSnapshot> wr = find_piece(server.snapshot(room_id).value(), Color::w, PieceType::R);
        return wr.has_value() && wr->state == PieceState::move;
    }));
    REQUIRE(wait_until(kWaitTimeout, [&server, &room_id] {
        std::optional<PieceSnapshot> br = find_piece(server.snapshot(room_id).value(), Color::b, PieceType::R);
        return br.has_value() && br->state == PieceState::move;
    }));

    client_a.close();
    client_b.close();
    server.stop();
}

TEST_CASE("the later-arriving matched client (black) sending a command targeting a white piece is silently ignored") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient client_a(server.port());
    TestClient client_b(server.port());
    const std::string room_id = login_and_play_pair(client_a, "playerA", client_b, "playerB");
    const size_t before = client_b.message_count();

    client_b.send("click 0 2");

    REQUIRE(client_b.wait_for_messages(before + 3, kWaitTimeout));
    CHECK(server.snapshot(room_id)->selected_w == std::nullopt);
    CHECK(server.snapshot(room_id)->selected_b == std::nullopt);

    client_a.close();
    client_b.close();
    server.stop();
}

}

TEST_SUITE("GameServer::login") {

TEST_CASE("a game command sent before logging in is silently dropped") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);
    server.apply_command(kRoomId, "print board");

    TestClient client(server.port());
    client.send("click 0 0");

    TestClient control(server.port());
    login_and_watch(control, "control", kRoomId);
    REQUIRE(control.wait_for_messages(3, kWaitTimeout));

    CHECK(server.snapshot(kRoomId)->selected_w == std::nullopt);
    CHECK(server.snapshot(kRoomId)->selected_b == std::nullopt);

    client.close();
    control.close();
    server.stop();
}

TEST_CASE("registering a fresh account succeeds and the reply carries the starting rating") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient client(server.port());
    const size_t before = client.message_count();
    client.send(AuthCommand::register_account("brachi", "secret").to_line());
    std::optional<AuthReply> reply = client.wait_for_auth_reply(before, kWaitTimeout);

    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::ok);
    CHECK(reply->rating() == constants::kStartingRating);

    client.close();
    server.stop();
}

TEST_CASE("after a successful register and being matched via play, a game command is accepted using the assigned color") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient client(server.port());
    TestClient opponent(server.port());
    const std::string room_id = login_and_play_pair(client, "brachi", opponent, "opponent");

    client.send("click 0 2");

    REQUIRE(wait_until(kWaitTimeout, [&server, &room_id] {
        std::optional<GameSnapshot> snap = server.snapshot(room_id);
        return snap.has_value() && snap->selected_w == Position{ 0, 2 };
    }));

    client.close();
    opponent.close();
    server.stop();
}

TEST_CASE("logging in with correct credentials from a second, fresh connection succeeds with the same account id") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient registerer(server.port());
    const size_t before_register = registerer.message_count();
    registerer.send(AuthCommand::register_account("brachi", "secret").to_line());
    std::optional<AuthReply> register_reply = registerer.wait_for_auth_reply(before_register, kWaitTimeout);
    REQUIRE(register_reply.has_value());
    REQUIRE(register_reply->kind() == AuthReply::Kind::ok);

    TestClient reconnecting(server.port());
    const size_t before_login = reconnecting.message_count();
    reconnecting.send(AuthCommand::login("brachi", "secret").to_line());
    std::optional<AuthReply> login_reply = reconnecting.wait_for_auth_reply(before_login, kWaitTimeout);

    REQUIRE(login_reply.has_value());
    CHECK(login_reply->kind() == AuthReply::Kind::ok);
    CHECK(login_reply->account_id() == register_reply->account_id());

    registerer.close();
    reconnecting.close();
    server.stop();
}

TEST_CASE("logging in with the wrong password fails") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient registerer(server.port());
    register_and_login(registerer, "brachi");

    TestClient attacker(server.port());
    const size_t before = attacker.message_count();
    attacker.send(AuthCommand::login("brachi", "wrong").to_line());
    std::optional<AuthReply> reply = attacker.wait_for_auth_reply(before, kWaitTimeout);

    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::fail);
    CHECK(reply->reason() == AuthReply::Reason::bad_credentials);

    registerer.close();
    attacker.close();
    server.stop();
}

TEST_CASE("a second login attempt on an already-authenticated connection is rejected") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient client(server.port());
    TestClient opponent(server.port());
    register_and_login(client, "brachi");

    const size_t before = client.message_count();
    client.send(AuthCommand::register_account("someone_else", "secret").to_line());
    std::optional<AuthReply> reply = client.wait_for_auth_reply(before, kWaitTimeout);

    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::fail);
    CHECK(reply->reason() == AuthReply::Reason::already_logged_in);

    const size_t play_before = client.message_count();
    client.send(LobbyCommand::play().to_line());
    std::optional<LobbyReply> searching = client.wait_for_lobby_reply(play_before, kWaitTimeout);
    REQUIRE(searching.has_value());
    REQUIRE(searching->kind() == LobbyReply::Kind::searching);

    register_and_login(opponent, "opponent");
    opponent.send(LobbyCommand::play().to_line());
    std::optional<LobbyReply> matched = client.wait_for_lobby_reply(play_before + 1, kWaitTimeout);
    REQUIRE(matched.has_value());
    REQUIRE(matched->kind() == LobbyReply::Kind::matched);
    REQUIRE(matched->color() == Color::w);
    const std::string room_id = *matched->room_code();

    client.send("click 0 2");
    REQUIRE(wait_until(kWaitTimeout, [&server, &room_id] {
        std::optional<GameSnapshot> snap = server.snapshot(room_id);
        return snap.has_value() && snap->selected_w == Position{ 0, 2 };
    }));

    client.close();
    opponent.close();
    server.stop();
}

TEST_CASE("registering a duplicate username fails") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient first(server.port());
    register_and_login(first, "brachi");

    TestClient second(server.port());
    const size_t before = second.message_count();
    second.send(AuthCommand::register_account("brachi", "different_secret").to_line());
    std::optional<AuthReply> reply = second.wait_for_auth_reply(before, kWaitTimeout);

    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::fail);
    CHECK(reply->reason() == AuthReply::Reason::username_taken);

    first.close();
    second.close();
    server.stop();
}

}

TEST_SUITE("GameServer::lobby") {

TEST_CASE("a lone play request gets an immediate lobby_searching reply") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient client(server.port());
    register_and_login(client, "player");
    const size_t before = client.message_count();
    client.send(LobbyCommand::play().to_line());
    std::optional<LobbyReply> reply = client.wait_for_lobby_reply(before, kWaitTimeout);

    REQUIRE(reply.has_value());
    CHECK(reply->kind() == LobbyReply::Kind::searching);

    client.close();
    server.stop();
}

TEST_CASE("two play requests from two different logged-in clients get matched into the same room with opposite colors") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient white(server.port());
    TestClient black(server.port());

    const std::string room_id = login_and_play_pair(white, "playerWhite", black, "playerBlack");
    CHECK_FALSE(room_id.empty());

    white.close();
    black.close();
    server.stop();
}

TEST_CASE("after matching, a game command sent by the matched connection reaches the room") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient white(server.port());
    TestClient black(server.port());
    const std::string room_id = login_and_play_pair(white, "playerWhite", black, "playerBlack");

    white.send("click 0 2");

    REQUIRE(wait_until(kWaitTimeout, [&server, &room_id] {
        std::optional<GameSnapshot> snap = server.snapshot(room_id);
        return snap.has_value() && snap->selected_w == Position{ 0, 2 };
    }));

    white.close();
    black.close();
    server.stop();
}

TEST_CASE("watching a room code that doesn't exist gets lobby_watch_fail room_not_found") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient client(server.port());
    register_and_login(client, "watcher");
    const size_t before = client.message_count();
    client.send(LobbyCommand::watch("NOSUCH1").to_line());
    std::optional<LobbyReply> reply = client.wait_for_lobby_reply(before, kWaitTimeout);

    REQUIRE(reply.has_value());
    CHECK(reply->kind() == LobbyReply::Kind::watch_fail);
    CHECK(reply->reason() == LobbyReply::WatchFailure::room_not_found);

    client.close();
    server.stop();
}

TEST_CASE("watching a room after one player disconnects still reports that player's seat as occupied") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);

    TestClient white(server.port());
    TestClient black(server.port());
    const std::string room_id = login_and_play_pair(white, "player", black, "opponent");

    black.close();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    TestClient watcher(server.port());
    register_and_login(watcher, "watcher");
    const size_t before = watcher.message_count();
    watcher.send(LobbyCommand::watch(room_id).to_line());
    std::optional<LobbyReply> reply = watcher.wait_for_lobby_reply(before, kWaitTimeout);

    REQUIRE(reply.has_value());
    REQUIRE(reply->kind() == LobbyReply::Kind::watch_joined);
    CHECK(reply->room_code() == room_id);
    CHECK(reply->white_occupied() == true);
    CHECK(reply->black_occupied() == true);

    white.close();
    watcher.close();
    server.stop();
}

TEST_CASE("a spectator joined via watch sending a game command does not affect the room") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.start(0);
    server.apply_command(kRoomId, "print board");

    TestClient spectator(server.port());
    login_and_watch(spectator, "spectator", kRoomId);
    const size_t before = spectator.message_count();

    spectator.send("click 0 2");

    REQUIRE(spectator.wait_for_messages(before + 3, kWaitTimeout));
    CHECK(server.snapshot(kRoomId)->selected_w == std::nullopt);
    CHECK(server.snapshot(kRoomId)->selected_b == std::nullopt);

    spectator.close();
    server.stop();
}

}
