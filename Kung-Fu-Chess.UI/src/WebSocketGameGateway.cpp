#include "WebSocketGameGateway.h"

#include <nlohmann/json.hpp>

#include "auth/AuthCommand.h"
#include "protocol/Command.h"
#include "protocol/GameSnapshotJson.h"
#include "lobby/LobbyCommand.h"

WebSocketGameGateway::WebSocketGameGateway(const std::string& host, uint16_t port, const std::string& path) {
    client_.init_asio();
    client_.set_access_channels(websocketpp::log::alevel::none);
    client_.clear_access_channels(websocketpp::log::alevel::all);
    client_.set_error_channels(websocketpp::log::elevel::none);

    client_.set_open_handler([this](websocketpp::connection_hdl) { connected_ = true; });
    client_.set_close_handler([this](websocketpp::connection_hdl) { connected_ = false; });
    client_.set_fail_handler([this](websocketpp::connection_hdl) { connected_ = false; });
    client_.set_message_handler([this](websocketpp::connection_hdl, WsClient::message_ptr msg) {
        const std::string& payload = msg->get_payload();

        // AuthReply::from_line only ever matches a strict "auth_ok ..."/"auth_fail ..."
        // prefix, and LobbyReply::from_line only ever matches a strict
        // "lobby_..." prefix -- disjoint from each other and from a JSON snapshot
        // payload (starting with '{'), so trying both first (in either order) is safe
        // and never misfires on a GameSnapshot broadcast.
        if (std::optional<AuthReply> reply = AuthReply::from_line(payload)) {
            std::lock_guard<std::mutex> lock(auth_mutex_);
            latest_auth_reply_ = std::move(reply);
            return;
        }

        if (std::optional<LobbyReply> reply = LobbyReply::from_line(payload)) {
            std::lock_guard<std::mutex> lock(lobby_mutex_);
            latest_lobby_reply_ = std::move(reply);
            return;
        }

        // Malformed JSON or an unexpected shape just drops this frame, same never-throw
        // policy send() follows; latest_snapshot_ is left as whatever it already was.
        try {
            GameSnapshot snapshot = nlohmann::json::parse(payload).get<GameSnapshot>();
            std::lock_guard<std::mutex> lock(snapshot_mutex_);
            latest_snapshot_ = std::move(snapshot);
        } catch (const std::exception&) {
        }
    });

    websocketpp::lib::error_code ec;
    WsClient::connection_ptr connection = client_.get_connection("ws://" + host + ":" + std::to_string(port) + path, ec);
    if (ec) {
        // Malformed URI or similar; nothing to connect to. Stay disconnected rather than
        // throwing, per this gateway's never-throw failure policy.
        return;
    }

    hdl_ = connection->get_handle();
    client_.connect(connection);
    io_thread_ = std::thread([this] { client_.run(); });
}

WebSocketGameGateway::~WebSocketGameGateway() {
    if (closed_.exchange(true) || !io_thread_.joinable()) {
        return;
    }

    // Like GameServer::stop(), client_.stop() mutates io_service state that io_thread_
    // concurrently touches, so it must run on that thread, not be called cross-thread
    // here; posting it (unconditionally, regardless of whether the close handshake
    // completes) also guarantees run() returns promptly, so the join below can't hang.
    client_.get_io_service().post([this]() {
        websocketpp::lib::error_code ec;
        client_.close(hdl_, websocketpp::close::status::normal, "", ec);
        client_.stop();
    });
    io_thread_.join();
}

void WebSocketGameGateway::send(const Command& command) {
    if (!connected_) {
        return;
    }

    client_.get_io_service().post([this, line = command.to_line()]() {
        websocketpp::lib::error_code ec;
        client_.send(hdl_, line, websocketpp::frame::opcode::text, ec);
    });
}

void WebSocketGameGateway::send_auth(const AuthCommand& command) {
    if (!connected_) {
        return;
    }

    client_.get_io_service().post([this, line = command.to_line()]() {
        websocketpp::lib::error_code ec;
        client_.send(hdl_, line, websocketpp::frame::opcode::text, ec);
    });
}

void WebSocketGameGateway::send_lobby(const LobbyCommand& command) {
    if (!connected_) {
        return;
    }

    client_.get_io_service().post([this, line = command.to_line()]() {
        websocketpp::lib::error_code ec;
        client_.send(hdl_, line, websocketpp::frame::opcode::text, ec);
    });
}

bool WebSocketGameGateway::is_connected() const {
    return connected_;
}

std::optional<GameSnapshot> WebSocketGameGateway::latest_snapshot() const {
    std::lock_guard<std::mutex> lock(snapshot_mutex_);
    return latest_snapshot_;
}

std::optional<AuthReply> WebSocketGameGateway::latest_auth_reply() const {
    std::lock_guard<std::mutex> lock(auth_mutex_);
    return latest_auth_reply_;
}

std::optional<LobbyReply> WebSocketGameGateway::latest_lobby_reply() const {
    std::lock_guard<std::mutex> lock(lobby_mutex_);
    return latest_lobby_reply_;
}
