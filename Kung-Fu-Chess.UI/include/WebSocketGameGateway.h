#pragma once

#include "auth/AuthReply.h"
#include "GameGateway.h"
#include "engine/GameSnapshot.h"
#include "lobby/LobbyReply.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#pragma warning(push, 0)
#include <websocketpp/client.hpp>
#include <websocketpp/config/asio_no_tls_client.hpp>
#pragma warning(pop)

class AuthCommand;
class Command;
class LobbyCommand;

class WebSocketGameGateway : public GameGateway {
public:
    WebSocketGameGateway(const std::string& host, uint16_t port, const std::string& path = "");
    ~WebSocketGameGateway() override;

    void send(const Command& command) override;

    void send_auth(const AuthCommand& command);

    void send_lobby(const LobbyCommand& command);

    // Drops the current connection (if any) and opens a fresh one to host:port,
    // e.g. after a lobby_redirect to a different live instance. Cached replies
    // and snapshots from the old connection are cleared.
    void reconnect(const std::string& host, uint16_t port, const std::string& path = "");

    bool is_connected() const;

    std::optional<GameSnapshot> latest_snapshot() const;

    std::optional<AuthReply> latest_auth_reply() const;

    std::optional<LobbyReply> latest_lobby_reply() const;

private:
    using WsClient = websocketpp::client<websocketpp::config::asio_client>;

    void connect_to(const std::string& host, uint16_t port, const std::string& path);
    void disconnect();
    void on_payload(const std::string& payload);

    std::optional<WsClient> client_;
    websocketpp::connection_hdl hdl_;
    std::thread io_thread_;
    std::atomic<bool> connected_{ false };

    mutable std::mutex snapshot_mutex_;
    mutable std::string pending_snapshot_;
    mutable std::optional<GameSnapshot> latest_snapshot_;

    mutable std::mutex auth_mutex_;
    std::optional<AuthReply> latest_auth_reply_;

    mutable std::mutex lobby_mutex_;
    std::optional<LobbyReply> latest_lobby_reply_;
};
