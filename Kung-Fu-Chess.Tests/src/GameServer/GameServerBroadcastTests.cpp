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

// See GameServer.h for why the vendor include is wrapped like this.
#pragma warning(push, 0)
#include <websocketpp/client.hpp>
#include <websocketpp/config/asio_no_tls_client.hpp>
#pragma warning(pop)

#include "AuthCommand.h"
#include "AuthReply.h"
#include "Constants.h"
#include "GameServer.h"
#include "Parser.h"
#include "Position.h"

namespace {

// The room id most tests in this file connect to and assert on; its
// connection path is "/" + kRoomId (see RoomIdUtils::from_resource).
const std::string kRoomId = "room1";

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

// Bound for asserting a message never arrives (an unrouted connection can
// never receive one, so this isn't a race against the tick loop).
constexpr std::chrono::milliseconds kShortTimeout{ 200 };

// Polls predicate() every 5ms until it's true or the timeout elapses; returns
// whether it became true in time. Needed for effects of an inbound WS message,
// which the server's io thread applies asynchronously from the test's view.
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

// A minimal test-side websocket client: connects to ws://localhost:<port>,
// collects every text message received on its own io thread. Message waits
// are timeout-bounded and close() forces its io thread to stop promptly, so
// a broken server fails the test instead of hanging it.
class TestClient {
public:
    // path is the WS request resource (e.g. "/roomA") GameServer routes this
    // connection's room by; defaults to "" (no room), matching the
    // invalid/empty-path policy in RoomIdUtils::from_resource.
    explicit TestClient(uint16_t port, const std::string& path = "") {
        client_.init_asio();
        client_.set_access_channels(websocketpp::log::alevel::none);
        client_.clear_access_channels(websocketpp::log::alevel::all);
        client_.set_error_channels(websocketpp::log::elevel::none);

        client_.set_message_handler([this](websocketpp::connection_hdl, WsClient::message_ptr msg) {
            std::lock_guard<std::mutex> lock(mutex_);
            messages_.push_back(msg->get_payload());
            cv_.notify_all();
        });

        websocketpp::lib::error_code ec;
        WsClient::connection_ptr con = client_.get_connection("ws://localhost:" + std::to_string(port) + path, ec);
        REQUIRE_FALSE(ec);
        hdl_ = con->get_handle();
        client_.connect(con);
        io_thread_ = std::thread([this] { client_.run(); });
    }

    ~TestClient() {
        close();
    }

    // Waits until at least `count` messages have arrived or the timeout
    // elapses; returns whether that many arrived in time.
    bool wait_for_messages(size_t count, std::chrono::milliseconds timeout) {
        std::unique_lock<std::mutex> lock(mutex_);
        return cv_.wait_for(lock, timeout, [this, count] { return messages_.size() >= count; });
    }

    std::string last_message() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return messages_.back();
    }

    // Number of messages received so far; lets a caller mark "from here" before
    // sending something and only look at what arrives after.
    size_t message_count() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return messages_.size();
    }

    // Polls for the first message at index >= from that parses as an AuthReply,
    // skipping any JSON broadcasts interleaved with it (order between a reply and
    // the tick loop's broadcasts isn't guaranteed). Returns std::nullopt if none
    // arrives within timeout.
    std::optional<AuthReply> wait_for_auth_reply(size_t from, std::chrono::milliseconds timeout) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        do {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                for (size_t i = from; i < messages_.size(); ++i) {
                    std::optional<AuthReply> reply = AuthReply::from_line(messages_[i]);
                    if (reply) {
                        return reply;
                    }
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        } while (std::chrono::steady_clock::now() < deadline);
        return std::nullopt;
    }

    // Sends a text frame to the server; fire-and-forget, same as a real client.
    void send(const std::string& payload) {
        websocketpp::lib::error_code ec;
        client_.send(hdl_, payload, websocketpp::frame::opcode::text, ec);
        REQUIRE_FALSE(ec);
    }

    // Closes the connection and joins the io thread. Idempotent. Like
    // GameServer::stop(), client_.stop() mutates io_service state that
    // io_thread_ concurrently touches, so it must run on that thread, not be
    // called cross-thread here; posting it (unconditionally, regardless of
    // whether the close handshake completes) also guarantees run() returns
    // promptly, so the join below can't hang.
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
    WsClient client_;
    websocketpp::connection_hdl hdl_;
    std::thread io_thread_;
    std::atomic<bool> closed_{ false };

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<std::string> messages_;
};

// Registers a fresh account on client and requires its auth_ok reply arrives in time,
// so client's seat gets claimed as a side effect (see GameServer's login flow) before
// the caller goes on to exercise it. Fails the calling test via REQUIRE on timeout or
// a fail reply.
void register_and_login(TestClient& client, const std::string& username) {
    const size_t before = client.message_count();
    client.send(AuthCommand::register_account(username, "secret").to_line());
    std::optional<AuthReply> reply = client.wait_for_auth_reply(before, kWaitTimeout);
    REQUIRE(reply.has_value());
    REQUIRE(reply->kind() == AuthReply::Kind::ok);
}

} // namespace

TEST_SUITE("GameServer::broadcast") {

TEST_CASE("a connected client receives a JSON broadcast after start") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client(server.port(), "/" + kRoomId);
    REQUIRE(client.wait_for_messages(1, kWaitTimeout));

    nlohmann::json json = nlohmann::json::parse(client.last_message());
    CHECK(json["board_width"] == 3);
    CHECK(json["board_height"] == 3);
    CHECK(json["pieces"].size() == 4);

    client.close();
    server.stop();
}

TEST_CASE("two independently connected clients in the same room both receive the same broadcast content") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client_a(server.port(), "/" + kRoomId);
    TestClient client_b(server.port(), "/" + kRoomId);
    REQUIRE(client_a.wait_for_messages(1, kWaitTimeout));
    REQUIRE(client_b.wait_for_messages(1, kWaitTimeout));

    CHECK(client_a.last_message() == client_b.last_message());

    client_a.close();
    client_b.close();
    server.stop();
}

TEST_CASE("a client that disconnects mid-session is dropped without affecting the other client's future broadcasts") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client_a(server.port(), "/" + kRoomId);
    TestClient client_b(server.port(), "/" + kRoomId);
    REQUIRE(client_a.wait_for_messages(1, kWaitTimeout));
    REQUIRE(client_b.wait_for_messages(1, kWaitTimeout));

    client_a.close();

    // client_b must keep receiving broadcasts well past the point client_a
    // disconnected, proving the server didn't crash and didn't stall.
    REQUIRE(client_b.wait_for_messages(5, kWaitTimeout));

    client_b.close();
    server.stop();
}

TEST_CASE("two clients connected to different room paths get independent games") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client_a(server.port(), "/roomA");
    TestClient client_b(server.port(), "/roomB");
    REQUIRE(client_a.wait_for_messages(1, kWaitTimeout));
    REQUIRE(client_b.wait_for_messages(1, kWaitTimeout));

    // client_a is the first (and only) connection to roomA, so logging in
    // claims white for it (see GameRoom::claim_seat).
    register_and_login(client_a, "playerA");
    client_a.send("click 0 2"); // (0,2) = wR, selects it in roomA only

    REQUIRE(wait_until(kWaitTimeout, [&server] {
        std::optional<GameSnapshot> snap = server.snapshot("roomA");
        return snap.has_value() && snap->selected_w == Position{ 0, 2 };
    }));
    CHECK(server.snapshot("roomB")->selected_w == std::nullopt);

    client_a.close();
    client_b.close();
    server.stop();
}

TEST_CASE("a client connecting with an empty path is never routed to any room") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client(server.port()); // no path -> unassociated
    CHECK_FALSE(client.wait_for_messages(1, kShortTimeout));

    client.send("click 0 0"); // dropped: not routed to any room

    // A real room must be unaffected and the server must still be alive.
    TestClient other(server.port(), "/" + kRoomId);
    REQUIRE(other.wait_for_messages(1, kWaitTimeout));
    CHECK(server.snapshot(kRoomId)->selected_w == std::nullopt);

    client.close();
    other.close();
    server.stop();
}

}

TEST_SUITE("GameServer::message_handler") {

TEST_CASE("a valid command line sent from a connected client is applied to the server") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client(server.port(), "/" + kRoomId);
    REQUIRE(client.wait_for_messages(1, kWaitTimeout));

    // client is the first (and only) connection to this room, so logging in
    // claims white for it (see GameRoom::claim_seat).
    register_and_login(client, "player");
    client.send("click 0 2"); // (0,2) = wR

    REQUIRE(wait_until(kWaitTimeout, [&server] {
        std::optional<GameSnapshot> snap = server.snapshot(kRoomId);
        return snap.has_value() && snap->selected_w == Position{ 0, 2 };
    }));

    client.close();
    server.stop();
}

TEST_CASE("a malformed command line sent from a connected client does not crash the server or change its snapshot") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client(server.port(), "/" + kRoomId);
    REQUIRE(client.wait_for_messages(1, kWaitTimeout));

    client.send("not a real command");

    // Wait for further broadcasts to prove the tick loop (and so the server)
    // is still alive after processing the malformed line.
    REQUIRE(client.wait_for_messages(3, kWaitTimeout));
    CHECK(server.snapshot(kRoomId)->selected_w == std::nullopt);

    client.close();
    server.stop();
}

}

TEST_SUITE("GameServer::color enforcement") {

TEST_CASE("the first client to connect to a room can select and move a white piece; the second client can select and move a black piece") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client_a(server.port(), "/" + kRoomId); // first to log in: claims white
    REQUIRE(client_a.wait_for_messages(1, kWaitTimeout));
    TestClient client_b(server.port(), "/" + kRoomId); // second to log in: claims black
    REQUIRE(client_b.wait_for_messages(1, kWaitTimeout));
    register_and_login(client_a, "playerA");
    register_and_login(client_b, "playerB");

    client_a.send("click 0 2"); // select wR
    REQUIRE(wait_until(kWaitTimeout, [&server] {
        std::optional<GameSnapshot> snap = server.snapshot(kRoomId);
        return snap.has_value() && snap->selected_w == Position{ 0, 2 };
    }));
    client_a.send("click 1 2"); // move wR sideways to (1,2)

    client_b.send("click 0 0"); // select bR
    REQUIRE(wait_until(kWaitTimeout, [&server] {
        std::optional<GameSnapshot> snap = server.snapshot(kRoomId);
        return snap.has_value() && snap->selected_b == Position{ 0, 0 };
    }));
    client_b.send("click 0 1"); // move bR down to (0,1)

    REQUIRE(wait_until(kWaitTimeout, [&server] {
        std::optional<PieceSnapshot> wr = find_piece(server.snapshot(kRoomId).value(), Color::w, PieceType::R);
        return wr.has_value() && wr->state == PieceState::move;
    }));
    REQUIRE(wait_until(kWaitTimeout, [&server] {
        std::optional<PieceSnapshot> br = find_piece(server.snapshot(kRoomId).value(), Color::b, PieceType::R);
        return br.has_value() && br->state == PieceState::move;
    }));

    client_a.close();
    client_b.close();
    server.stop();
}

TEST_CASE("the second client (black) sending a command targeting a white piece is silently ignored") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client_a(server.port(), "/" + kRoomId); // first to log in: claims white
    REQUIRE(client_a.wait_for_messages(1, kWaitTimeout));
    TestClient client_b(server.port(), "/" + kRoomId); // second to log in: claims black
    REQUIRE(client_b.wait_for_messages(1, kWaitTimeout));
    register_and_login(client_a, "playerA");
    register_and_login(client_b, "playerB");

    client_b.send("click 0 2"); // wR belongs to white, not black

    // Wait for further broadcasts to prove the tick loop (and so the server)
    // is still alive after processing the wrong-color command.
    REQUIRE(client_b.wait_for_messages(3, kWaitTimeout));
    CHECK(server.snapshot(kRoomId)->selected_w == std::nullopt);
    CHECK(server.snapshot(kRoomId)->selected_b == std::nullopt);

    client_a.close();
    client_b.close();
    server.stop();
}

TEST_CASE("a third client connecting after both seats are taken is a spectator whose commands are silently ignored") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client_a(server.port(), "/" + kRoomId); // first to log in: claims white
    REQUIRE(client_a.wait_for_messages(1, kWaitTimeout));
    TestClient client_b(server.port(), "/" + kRoomId); // second to log in: claims black
    REQUIRE(client_b.wait_for_messages(1, kWaitTimeout));
    TestClient client_c(server.port(), "/" + kRoomId); // third to log in: spectator, both seats taken
    REQUIRE(client_c.wait_for_messages(1, kWaitTimeout));
    register_and_login(client_a, "playerA");
    register_and_login(client_b, "playerB");
    register_and_login(client_c, "playerC");

    client_c.send("click 0 2"); // wR; dropped regardless of the target cell

    // Wait for further broadcasts to prove the tick loop (and so the server)
    // is still alive after processing the spectator's command.
    REQUIRE(client_c.wait_for_messages(3, kWaitTimeout));
    CHECK(server.snapshot(kRoomId)->selected_w == std::nullopt);
    CHECK(server.snapshot(kRoomId)->selected_b == std::nullopt);

    client_a.close();
    client_b.close();
    client_c.close();
    server.stop();
}

}

TEST_SUITE("GameServer::login") {

TEST_CASE("a game command sent before logging in is silently dropped") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client(server.port(), "/" + kRoomId);
    REQUIRE(client.wait_for_messages(1, kWaitTimeout));

    client.send("click 0 0"); // not logged in yet; must be dropped

    // Wait for further broadcasts to prove the tick loop (and so the server)
    // is still alive after processing the pre-login command.
    REQUIRE(client.wait_for_messages(3, kWaitTimeout));
    CHECK(server.snapshot(kRoomId)->selected_w == std::nullopt);
    CHECK(server.snapshot(kRoomId)->selected_b == std::nullopt);

    client.close();
    server.stop();
}

TEST_CASE("registering a fresh account succeeds and the reply carries the starting rating") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client(server.port(), "/" + kRoomId);
    REQUIRE(client.wait_for_messages(1, kWaitTimeout));

    const size_t before = client.message_count();
    client.send(AuthCommand::register_account("brachi", "secret").to_line());
    std::optional<AuthReply> reply = client.wait_for_auth_reply(before, kWaitTimeout);

    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::ok);
    CHECK(reply->rating() == constants::kStartingRating);

    client.close();
    server.stop();
}

TEST_CASE("after a successful register, a game command is accepted using the claimed color") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client(server.port(), "/" + kRoomId);
    REQUIRE(client.wait_for_messages(1, kWaitTimeout));

    // The first successfully-logged-in connection to a room claims white.
    register_and_login(client, "brachi");
    client.send("click 0 2"); // (0,2) = wR

    REQUIRE(wait_until(kWaitTimeout, [&server] {
        std::optional<GameSnapshot> snap = server.snapshot(kRoomId);
        return snap.has_value() && snap->selected_w == Position{ 0, 2 };
    }));

    client.close();
    server.stop();
}

TEST_CASE("logging in with correct credentials from a second, fresh connection succeeds with the same account id") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient registerer(server.port(), "/" + kRoomId);
    REQUIRE(registerer.wait_for_messages(1, kWaitTimeout));
    const size_t before_register = registerer.message_count();
    registerer.send(AuthCommand::register_account("brachi", "secret").to_line());
    std::optional<AuthReply> register_reply = registerer.wait_for_auth_reply(before_register, kWaitTimeout);
    REQUIRE(register_reply.has_value());
    REQUIRE(register_reply->kind() == AuthReply::Kind::ok);

    // A second, independent connection logging in as the same account (not the same socket).
    TestClient reconnecting(server.port(), "/" + kRoomId);
    REQUIRE(reconnecting.wait_for_messages(1, kWaitTimeout));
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
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient registerer(server.port(), "/" + kRoomId);
    REQUIRE(registerer.wait_for_messages(1, kWaitTimeout));
    register_and_login(registerer, "brachi");

    TestClient attacker(server.port(), "/" + kRoomId);
    REQUIRE(attacker.wait_for_messages(1, kWaitTimeout));
    const size_t before = attacker.message_count();
    attacker.send(AuthCommand::login("brachi", "wrong").to_line());
    std::optional<AuthReply> reply = attacker.wait_for_auth_reply(before, kWaitTimeout);

    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::fail);
    CHECK(reply->reason() == "bad_credentials");

    registerer.close();
    attacker.close();
    server.stop();
}

TEST_CASE("a second login attempt on an already-authenticated connection is rejected") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient client(server.port(), "/" + kRoomId);
    REQUIRE(client.wait_for_messages(1, kWaitTimeout));
    register_and_login(client, "brachi"); // claims white

    const size_t before = client.message_count();
    client.send(AuthCommand::register_account("someone_else", "secret").to_line());
    std::optional<AuthReply> reply = client.wait_for_auth_reply(before, kWaitTimeout);

    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::fail);
    CHECK(reply->reason() == "already_logged_in");

    // The connection's original login/seat is unaffected; it can still act as white.
    client.send("click 0 2"); // (0,2) = wR
    REQUIRE(wait_until(kWaitTimeout, [&server] {
        std::optional<GameSnapshot> snap = server.snapshot(kRoomId);
        return snap.has_value() && snap->selected_w == Position{ 0, 2 };
    }));

    client.close();
    server.stop();
}

TEST_CASE("registering a duplicate username fails") {
    GameServer server(":memory:", make_board);
    server.start(0);

    TestClient first(server.port(), "/" + kRoomId);
    REQUIRE(first.wait_for_messages(1, kWaitTimeout));
    register_and_login(first, "brachi");

    TestClient second(server.port(), "/" + kRoomId);
    REQUIRE(second.wait_for_messages(1, kWaitTimeout));
    const size_t before = second.message_count();
    second.send(AuthCommand::register_account("brachi", "different_secret").to_line());
    std::optional<AuthReply> reply = second.wait_for_auth_reply(before, kWaitTimeout);

    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::fail);
    CHECK(reply->reason() == "username_taken");

    first.close();
    second.close();
    server.stop();
}

}
