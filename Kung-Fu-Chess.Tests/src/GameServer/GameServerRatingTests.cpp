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
#include "rating/EloRating.h"
#include "allocator/InMemoryInstanceDirectory.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "auth/InMemoryAccountStore.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "server/GameServer.h"
#include "lobby/LobbyCommand.h"
#include "lobby/LobbyReply.h"
#include "protocol/Parser.h"

namespace {

Board make_board() {
    return Parser::parse_board({
        "wR . bK",
        ".  wK .",
    });
}

const long long kMoveMsPerCell = 20;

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
    REQUIRE(black_matched->color() == Color::b);

    std::optional<LobbyReply> white_matched = white.wait_for_lobby_reply(white_before + 1, kWaitTimeout);
    REQUIRE(white_matched.has_value());
    REQUIRE(white_matched->kind() == LobbyReply::Kind::matched);
    REQUIRE(white_matched->color() == Color::w);

    REQUIRE(white_matched->room_code() == black_matched->room_code());
    return *white_matched->room_code();
}

int fetch_rating(uint16_t port, const std::string& username) {
    TestClient client(port);
    client.send(AuthCommand::login(username, "secret").to_line());
    std::optional<AuthReply> reply = client.wait_for_auth_reply(0, kWaitTimeout);
    REQUIRE(reply.has_value());
    REQUIRE(reply->kind() == AuthReply::Kind::ok);
    REQUIRE(reply->rating().has_value());
    const int rating = *reply->rating();
    client.close();
    return rating;
}

}

TEST_SUITE("GameServer rating updates") {

TEST_CASE("a king-capture win between two equally-rated accounts updates both ratings by the Elo deltas") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, kMoveMsPerCell);
    server.start(0);

    TestClient white(server.port());
    TestClient black(server.port());
    login_and_play_pair(white, "ratingWinner", black, "ratingLoser");

    white.send("click 0 0");
    white.send("click 2 0");
    std::this_thread::sleep_for(std::chrono::milliseconds(kMoveMsPerCell * 2 + 300));

    white.close();
    black.close();

    const RatingDeltas expected = EloRating::compute(constants::kStartingRating, constants::kStartingRating);
    CHECK(fetch_rating(server.port(), "ratingWinner") == constants::kStartingRating + expected.winner_delta);
    CHECK(fetch_rating(server.port(), "ratingLoser") == constants::kStartingRating + expected.loser_delta);

    const std::optional<int> winner_id = accounts.authenticate("ratingWinner", "secret");
    REQUIRE(winner_id.has_value());
    CHECK(accounts.rating(*winner_id) == constants::kStartingRating + expected.winner_delta);

    server.stop();
}

TEST_CASE("a room that never finishes leaves both ratings unchanged after many ticks") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, kMoveMsPerCell);
    server.start(0);

    TestClient white(server.port());
    TestClient black(server.port());
    login_and_play_pair(white, "unfinishedWhite", black, "unfinishedBlack");

    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    white.close();
    black.close();

    CHECK(fetch_rating(server.port(), "unfinishedWhite") == constants::kStartingRating);
    CHECK(fetch_rating(server.port(), "unfinishedBlack") == constants::kStartingRating);

    server.stop();
}

}
