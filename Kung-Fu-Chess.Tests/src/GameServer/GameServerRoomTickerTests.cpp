#include "ThirdParty/doctest.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <stdexcept>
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
#include "server/GameRoom.h"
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

GameServer::RoomTicker throws_for(const std::string& throwing_room_id) {
    return [throwing_room_id](const std::string& room_id, GameRoom& room, int milliseconds) {
        if (room_id == throwing_room_id) {
            throw std::runtime_error("boom");
        }
        room.tick(milliseconds);
    };
}

GameServer::RoomTicker throws_non_std_exception_for(const std::string& throwing_room_id) {
    return [throwing_room_id](const std::string& room_id, GameRoom& room, int milliseconds) {
        if (room_id == throwing_room_id) {
            throw 42;
        }
        room.tick(milliseconds);
    };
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
        return wait_for_matching<AuthReply>(from, timeout, &AuthReply::from_line);
    }

    std::optional<LobbyReply> wait_for_lobby_reply(size_t from, std::chrono::milliseconds timeout) {
        return wait_for_matching<LobbyReply>(from, timeout, &LobbyReply::from_line);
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
    return *white_matched->room_code();
}

}


TEST_SUITE("GameServer::RoomTicker") {

TEST_CASE("a throwing room does not stop other rooms from ticking") {
    const long long move_ms_per_cell = 100;
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, move_ms_per_cell, throws_for("bad-room"));

    server.start(0);
    server.apply_command("bad-room", "print board");
    server.apply_command("good-room", "click 0 2");
    server.apply_command("good-room", "click 0 1");
    std::this_thread::sleep_for(std::chrono::milliseconds(move_ms_per_cell + 100));
    server.stop();

    std::optional<PieceSnapshot> wr = find_piece(server.snapshot("good-room").value(), Color::w, PieceType::R);
    REQUIRE(wr.has_value());
    CHECK(wr->pixels_location.x == 0);
    CHECK(wr->pixels_location.y == constants::kCellSizePx);
}

TEST_CASE("a throwing room does not flip the server off entirely; matchmaking keeps working") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, GameEngine::kDefaultMoveMsPerCell, throws_for("bad-room"));

    server.start(0);
    server.apply_command("bad-room", "print board");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    TestClient white(server.port());
    TestClient black(server.port());
    const std::string room_id = login_and_play_pair(white, "playerWhite", black, "playerBlack");

    CHECK_FALSE(room_id.empty());

    white.close();
    black.close();
    server.stop();
}

TEST_CASE("a room that fails once and then recovers resumes ticking normally") {
    const long long move_ms_per_cell = 100;
    std::atomic<bool> thrown{ false };
    GameServer::RoomTicker ticker = [&thrown](const std::string& room_id, GameRoom& room, int milliseconds) {
        if (room_id == "flaky-room" && !thrown.exchange(true)) {
            throw std::runtime_error("boom");
        }
        room.tick(milliseconds);
    };
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, move_ms_per_cell, ticker);

    server.start(0);
    server.apply_command("flaky-room", "click 0 2");
    server.apply_command("flaky-room", "click 0 1");
    std::this_thread::sleep_for(std::chrono::milliseconds(move_ms_per_cell + 200));
    server.stop();

    std::optional<PieceSnapshot> wr = find_piece(server.snapshot("flaky-room").value(), Color::w, PieceType::R);
    REQUIRE(wr.has_value());
    CHECK(wr->pixels_location.x == 0);
    CHECK(wr->pixels_location.y == constants::kCellSizePx);
}

TEST_CASE("a room that throws a non-std::exception does not crash the process and other rooms keep ticking") {
    const long long move_ms_per_cell = 100;
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, move_ms_per_cell, throws_non_std_exception_for("bad-room"));

    server.start(0);
    server.apply_command("bad-room", "print board");
    server.apply_command("good-room", "click 0 2");
    server.apply_command("good-room", "click 0 1");
    std::this_thread::sleep_for(std::chrono::milliseconds(move_ms_per_cell + 100));
    server.stop();

    std::optional<PieceSnapshot> wr = find_piece(server.snapshot("good-room").value(), Color::w, PieceType::R);
    REQUIRE(wr.has_value());
    CHECK(wr->pixels_location.x == 0);
    CHECK(wr->pixels_location.y == constants::kCellSizePx);
}

TEST_CASE("start then stop with a permanently-throwing room shuts down cleanly without hanging or crashing") {
    GameServer::RoomTicker ticker = [](const std::string&, GameRoom&, int) -> void {
        throw std::runtime_error("boom");
    };
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, GameEngine::kDefaultMoveMsPerCell, ticker);

    server.start(0);
    server.apply_command(kTestRoomId, "print board");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    server.stop();

    CHECK(true);
}

}
