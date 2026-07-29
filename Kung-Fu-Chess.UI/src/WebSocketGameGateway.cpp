#include "WebSocketGameGateway.h"

#include <nlohmann/json.hpp>

#include "auth/AuthCommand.h"
#include "protocol/Command.h"
#include "protocol/GameSnapshotJson.h"
#include "lobby/LobbyCommand.h"

namespace {

constexpr char kJsonObjectStart = '{';

bool is_snapshot(const std::string& payload) {
    return !payload.empty() && payload.front() == kJsonObjectStart;
}

}

WebSocketGameGateway::WebSocketGameGateway(const std::string& host, uint16_t port, const std::string& path) {
    connect_to(host, port, path);
}

WebSocketGameGateway::~WebSocketGameGateway() {
    disconnect();
}

void WebSocketGameGateway::connect_to(const std::string& host, uint16_t port, const std::string& path) {
    client_.emplace();
    client_->init_asio();
    client_->set_access_channels(websocketpp::log::alevel::none);
    client_->clear_access_channels(websocketpp::log::alevel::all);
    client_->set_error_channels(websocketpp::log::elevel::none);

    client_->set_open_handler([this](websocketpp::connection_hdl) { connected_ = true; });
    client_->set_close_handler([this](websocketpp::connection_hdl) { connected_ = false; });
    client_->set_fail_handler([this](websocketpp::connection_hdl) { connected_ = false; });
    client_->set_message_handler([this](websocketpp::connection_hdl, WsClient::message_ptr msg) {
        on_payload(msg->get_payload());
    });

    websocketpp::lib::error_code ec;
    WsClient::connection_ptr connection =
        client_->get_connection("ws://" + host + ":" + std::to_string(port) + path, ec);
    if (ec) {
        return;
    }

    hdl_ = connection->get_handle();
    client_->connect(connection);
    io_thread_ = std::thread([this] { client_->run(); });
}

void WebSocketGameGateway::disconnect() {
    if (!client_ || !io_thread_.joinable()) {
        return;
    }

    client_->get_io_service().post([this]() {
        websocketpp::lib::error_code ec;
        client_->close(hdl_, websocketpp::close::status::normal, "", ec);
        client_->stop();
    });
    io_thread_.join();
    connected_ = false;
}

void WebSocketGameGateway::reconnect(const std::string& host, uint16_t port, const std::string& path) {
    disconnect();

    {
        std::lock_guard<std::mutex> lock(snapshot_mutex_);
        pending_snapshot_.clear();
        latest_snapshot_.reset();
    }
    {
        std::lock_guard<std::mutex> lock(auth_mutex_);
        latest_auth_reply_.reset();
    }
    {
        std::lock_guard<std::mutex> lock(lobby_mutex_);
        latest_lobby_reply_.reset();
    }

    connect_to(host, port, path);
}

void WebSocketGameGateway::on_payload(const std::string& payload) {
    if (is_snapshot(payload)) {
        std::lock_guard<std::mutex> lock(snapshot_mutex_);
        pending_snapshot_ = payload;
        return;
    }

    if (std::optional<AuthReply> reply = AuthReply::from_line(payload)) {
        std::lock_guard<std::mutex> lock(auth_mutex_);
        latest_auth_reply_ = std::move(reply);
        return;
    }

    if (std::optional<LobbyReply> reply = LobbyReply::from_line(payload)) {
        std::lock_guard<std::mutex> lock(lobby_mutex_);
        latest_lobby_reply_ = std::move(reply);
    }
}

void WebSocketGameGateway::send(const Command& command) {
    if (!connected_) {
        return;
    }

    client_->get_io_service().post([this, line = command.to_line()]() {
        websocketpp::lib::error_code ec;
        client_->send(hdl_, line, websocketpp::frame::opcode::text, ec);
    });
}

void WebSocketGameGateway::send_auth(const AuthCommand& command) {
    if (!connected_) {
        return;
    }

    client_->get_io_service().post([this, line = command.to_line()]() {
        websocketpp::lib::error_code ec;
        client_->send(hdl_, line, websocketpp::frame::opcode::text, ec);
    });
}

void WebSocketGameGateway::send_lobby(const LobbyCommand& command) {
    if (!connected_) {
        return;
    }

    client_->get_io_service().post([this, line = command.to_line()]() {
        websocketpp::lib::error_code ec;
        client_->send(hdl_, line, websocketpp::frame::opcode::text, ec);
    });
}

bool WebSocketGameGateway::is_connected() const {
    return connected_;
}

std::optional<GameSnapshot> WebSocketGameGateway::latest_snapshot() const {
    std::string payload;
    {
        std::lock_guard<std::mutex> lock(snapshot_mutex_);
        payload.swap(pending_snapshot_);
    }

    if (!payload.empty()) {
        try {
            latest_snapshot_ = nlohmann::json::parse(payload).get<GameSnapshot>();
        } catch (const std::exception&) {
        }
    }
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
