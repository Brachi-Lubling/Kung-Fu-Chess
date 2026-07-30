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

#pragma warning(push, 0)
#include <websocketpp/client.hpp>
#include <websocketpp/config/asio_no_tls_client.hpp>
#pragma warning(pop)

#include "auth/AuthCommand.h"
#include "auth/AuthReply.h"
#include "Constants.h"
#include "engine/GameEngine.h"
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

    size_t message_count() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return messages_.size();
    }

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
    WsClient client_;
    websocketpp::connection_hdl hdl_;
    std::thread io_thread_;
    std::atomic<bool> closed_{ false };

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    bool connected_ = false;
    std::vector<std::string> messages_;
};

}


TEST_SUITE("GameServer::start/stop") {

TEST_CASE("start then stop returns promptly without hanging or crashing") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);

    server.start(0);
    server.stop();

    CHECK_FALSE(server.snapshot(kTestRoomId).has_value());
}

TEST_CASE("a command applied while the tick thread is running is eventually reflected in snapshot") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);

    server.start(0);
    server.apply_command(kTestRoomId, "click 0 2");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    server.stop();

    CHECK(server.snapshot(kTestRoomId)->selected_w == Position{ 0, 2 });
}

TEST_CASE("the tick thread advances the clock on its own with no external tick call") {
    const long long move_ms_per_cell = 100;
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, move_ms_per_cell);

    server.start(0);
    server.apply_command(kTestRoomId, "click 0 2");
    server.apply_command(kTestRoomId, "click 0 1");
    std::this_thread::sleep_for(std::chrono::milliseconds(move_ms_per_cell + 100));
    server.stop();

    std::optional<PieceSnapshot> wr = find_piece(server.snapshot(kTestRoomId).value(), Color::w, PieceType::R);
    REQUIRE(wr.has_value());
    CHECK(wr->pixels_location.x == 0);
    CHECK(wr->pixels_location.y == constants::kCellSizePx);
}

TEST_CASE("stop is idempotent when called twice in a row") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);

    server.start(0);
    server.stop();
    server.stop();

    CHECK_FALSE(server.snapshot(kTestRoomId).has_value());
}

TEST_CASE("a server that goes out of scope while still running tears down cleanly") {
    {
        InMemoryAccountStore accounts;
        InMemoryInstanceDirectory instances;
        InMemoryMatchHandoffStore handoffs;
        InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
        GameServer server(accounts, instances, handoffs, matchmaker, make_board);
        server.start(0);
    }

    CHECK(true);
}

TEST_CASE("stop joins every partition's tick thread, not just one") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);

    server.start(0);
    for (int i = 0; i < 3 * constants::kTickThreadCount; ++i) {
        server.apply_command("room-" + std::to_string(i), "click 0 2");
    }
    server.stop();

    CHECK(true);
}

TEST_CASE("many rooms spanning every partition tick independently with no cross-contamination") {
    const long long move_ms_per_cell = 100;
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, move_ms_per_cell);
    const int room_count = 3 * constants::kTickThreadCount;

    server.start(0);
    for (int i = 0; i < room_count; ++i) {
        const std::string room_id = "room-" + std::to_string(i);
        server.apply_command(room_id, "click 0 2");
        server.apply_command(room_id, "click 0 1");
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(move_ms_per_cell + 100));
    server.stop();

    for (int i = 0; i < room_count; ++i) {
        const std::string room_id = "room-" + std::to_string(i);
        std::optional<PieceSnapshot> wr = find_piece(server.snapshot(room_id).value(), Color::w, PieceType::R);
        REQUIRE(wr.has_value());
        CHECK(wr->pixels_location.x == 0);
        CHECK(wr->pixels_location.y == constants::kCellSizePx);
    }
}

TEST_CASE("creating many rooms while tick threads are already running doesn't crash or corrupt state") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    const int room_count = 20;

    server.start(0);
    for (int i = 0; i < room_count; ++i) {
        server.apply_command("fresh-room-" + std::to_string(i), "click 0 2");
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    server.stop();

    for (int i = 0; i < room_count; ++i) {
        const std::string room_id = "fresh-room-" + std::to_string(i);
        CHECK(server.snapshot(room_id)->selected_w == Position{ 0, 2 });
    }
}

TEST_CASE("start() throws when the requested port is already bound by another server") {
    InMemoryAccountStore accounts_a;
    InMemoryInstanceDirectory instances_a;
    InMemoryMatchHandoffStore handoffs_a;
    InMemoryMatchmaker matchmaker_a(instances_a, constants::kCapacityPerInstance);
    GameServer server_a(accounts_a, instances_a, handoffs_a, matchmaker_a, make_board);
    InMemoryAccountStore accounts_b;
    InMemoryInstanceDirectory instances_b;
    InMemoryMatchHandoffStore handoffs_b;
    InMemoryMatchmaker matchmaker_b(instances_b, constants::kCapacityPerInstance);
    GameServer server_b(accounts_b, instances_b, handoffs_b, matchmaker_b, make_board);

    server_a.start(0);

    CHECK_THROWS_AS(server_b.start(server_a.port()), websocketpp::exception);

    server_a.stop();
}

TEST_CASE("after a failed start(), the same server can be started again on a different port and works normally") {
    InMemoryAccountStore accounts_a;
    InMemoryInstanceDirectory instances_a;
    InMemoryMatchHandoffStore handoffs_a;
    InMemoryMatchmaker matchmaker_a(instances_a, constants::kCapacityPerInstance);
    GameServer server_a(accounts_a, instances_a, handoffs_a, matchmaker_a, make_board);
    InMemoryAccountStore accounts_b;
    InMemoryInstanceDirectory instances_b;
    InMemoryMatchHandoffStore handoffs_b;
    InMemoryMatchmaker matchmaker_b(instances_b, constants::kCapacityPerInstance);
    GameServer server_b(accounts_b, instances_b, handoffs_b, matchmaker_b, make_board);

    server_a.start(0);
    CHECK_THROWS_AS(server_b.start(server_a.port()), websocketpp::exception);

    server_b.start(0);
    server_b.apply_command(kTestRoomId, "click 0 2");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    CHECK(server_b.snapshot(kTestRoomId)->selected_w == Position{ 0, 2 });

    TestClient client(server_b.port());
    client.send(AuthCommand::register_account("brachi", "secret").to_line());
    std::optional<AuthReply> reply = client.wait_for_auth_reply(0, kWaitTimeout);
    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::ok);

    client.close();
    server_a.stop();
    server_b.stop();
}

TEST_CASE("stop() after a failed start() is a safe no-op with no hang or crash") {
    InMemoryAccountStore accounts_a;
    InMemoryInstanceDirectory instances_a;
    InMemoryMatchHandoffStore handoffs_a;
    InMemoryMatchmaker matchmaker_a(instances_a, constants::kCapacityPerInstance);
    GameServer server_a(accounts_a, instances_a, handoffs_a, matchmaker_a, make_board);
    InMemoryAccountStore accounts_b;
    InMemoryInstanceDirectory instances_b;
    InMemoryMatchHandoffStore handoffs_b;
    InMemoryMatchmaker matchmaker_b(instances_b, constants::kCapacityPerInstance);
    GameServer server_b(accounts_b, instances_b, handoffs_b, matchmaker_b, make_board);

    server_a.start(0);
    CHECK_THROWS_AS(server_b.start(server_a.port()), websocketpp::exception);

    server_b.stop();

    CHECK_FALSE(server_b.snapshot(kTestRoomId).has_value());

    server_a.stop();
}

}
