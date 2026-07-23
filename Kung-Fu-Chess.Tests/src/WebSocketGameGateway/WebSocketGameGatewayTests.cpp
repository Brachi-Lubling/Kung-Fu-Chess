#include "ThirdParty/doctest.h"

#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// See GameServer.h for why the vendor include is wrapped like this.
#pragma warning(push, 0)
#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>
#pragma warning(pop)

#include "Command.h"
#include "WebSocketGameGateway.h"

namespace {

constexpr std::chrono::milliseconds kWaitTimeout{ 2000 };
constexpr std::chrono::milliseconds kPollInterval{ 5 };

// Polls predicate until it's true or kWaitTimeout elapses; returns whether it became true
// in time. is_connected() is a plain polled flag (no condition variable behind it), so
// this is the same bounded-poll shape GameServerBroadcastTests.cpp uses for messages.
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

// A minimal test-side websocket server: the inverse of GameServerBroadcastTests.cpp's
// TestClient. Accepts connections on localhost and records every text frame it receives,
// so tests can assert on what a WebSocketGameGateway actually sent.
class TestServer {
public:
    TestServer() {
        server_.init_asio();
        server_.set_access_channels(websocketpp::log::alevel::none);
        server_.clear_access_channels(websocketpp::log::alevel::all);
        server_.set_error_channels(websocketpp::log::elevel::none);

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

    // Same reasoning as GameServer::stop(): mutating transport state from a foreign
    // thread would race the io thread's own outstanding async work, so post the
    // teardown onto the server's own io_service and join afterward.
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

private:
    WsServer server_;
    std::thread io_thread_;
    uint16_t port_{ 0 };

    mutable std::mutex mutex_;
    std::vector<std::string> frames_;
};

// A port nothing is listening on: briefly binding then destroying a TestServer reserves
// and then releases an OS-assigned port, rather than guessing a fixed number that might
// collide with something else on the machine.
uint16_t unused_port() {
    TestServer reserved;
    return reserved.port();
}

} // namespace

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
