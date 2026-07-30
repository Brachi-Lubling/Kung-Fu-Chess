#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#pragma warning(push, 0)
#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>
#pragma warning(pop)

#include "allocator/InstanceDirectory.h"
#include "auth/AccountStore.h"
#include "Constants.h"
#include "engine/GameEngine.h"
#include "lobby/LobbyCoordinator.h"
#include "lobby/MatchHandoffStore.h"
#include "matchmaker/Matchmaker.h"
#include "server/ConnectionRegistry.h"
#include "server/GameRoom.h"
#include "engine/GameSnapshot.h"
#include "protocol/Parser.h"
#include "server/RoomRegistry.h"
#include "server/SessionStore.h"
#include "board/Types.h"

class GameServer {
public:
    using BoardFactory = std::function<Board()>;
    using RoomTicker = std::function<void(const std::string& room_id, GameRoom& room, int milliseconds)>;
    using SnapshotPublisher =
        std::function<void(const std::string& room_id, const GameRoom& room, const std::string& payload)>;
    // Sends a single reply line (auth/lobby) to one connection. Defaults to a real
    // socket send via ConnectionRegistry; a production Shard (no socket of its own --
    // see start_ticking()) injects one that publishes onto a Redis reply channel instead.
    using ReplySender = std::function<void(ConnectionId connection_id, const std::string& line)>;

    explicit GameServer(AccountStore& accounts, InstanceDirectory& instances, MatchHandoffStore& handoffs,
                         Matchmaker& matchmaker, BoardFactory board_factory = &Parser::standard_starting_board,
                         long long move_ms_per_cell = GameEngine::kDefaultMoveMsPerCell,
                         RoomTicker room_ticker = [](const std::string&, GameRoom& room, int milliseconds) {
                             room.tick(milliseconds);
                         },
                         SnapshotPublisher publisher = nullptr, std::string instance_id = "local",
                         std::string host = constants::kServerHost, uint16_t port = constants::kServerPort,
                         ReplySender reply_sender = nullptr);
    ~GameServer();

    void tick(int milliseconds);

    void apply_command(const std::string& room_id, const std::string& line, Color acting_color = Color::w);

    std::optional<GameSnapshot> snapshot(const std::string& room_id) const;

    // Transport-agnostic dispatch: auth vs lobby vs in-room command, purely by
    // ConnectionId. Recognizes constants::kDisconnectSentinel as a Gateway-forwarded
    // disconnect notification. The real socket path (on_message) and a production
    // Shard's Redis command-channel subscriber both call this directly.
    void handle_line(ConnectionId id, const std::string& line);

    // Starts just the tick/matchmaking threads, no socket -- what a production Shard
    // uses (it talks to its Gateway over Redis instead, wired by the caller through
    // ReplySender/SnapshotPublisher and by calling handle_line directly).
    void start_ticking();

    // Starts a real listening socket in addition to the tick/matchmaking threads. Kept
    // for tests that want to drive GameServer over an actual websocket end-to-end;
    // production no longer calls this (see start_ticking()).
    void start(uint16_t port);

    uint16_t port() const;

    void stop();

private:
    void launch_worker_threads();

    void run_partition_tick_loop(size_t partition_index);

    void tick_and_publish_room(const RoomRegistry::Entry& entry);

    void run_matchmaking_loop();

    void broadcast(const GameRoom& room, const std::string& payload);

    using WsServer = websocketpp::server<websocketpp::config::asio>;

    bool has_unsent_payload(websocketpp::connection_hdl hdl);

    void send_to(websocketpp::connection_hdl hdl, const std::string& payload);

    void configure_ws_server();

    void install_handlers();

    void on_open(websocketpp::connection_hdl hdl);
    void on_close(websocketpp::connection_hdl hdl);

    void on_message(websocketpp::connection_hdl hdl, WsServer::message_ptr msg);

    // Runs the same forfeit-routing on_close already does, but by ConnectionId alone --
    // callable both from a real socket close and from a Gateway's forwarded sentinel.
    void handle_disconnect(ConnectionId id);

    bool try_handle_auth(ConnectionId id, bool already_logged_in, const std::string& line);

    void send_to_id(ConnectionId id, const std::string& payload);

    BoardFactory board_factory_;
    long long move_ms_per_cell_;
    RoomTicker room_ticker_;
    SnapshotPublisher publisher_;
    ReplySender reply_sender_;
    AccountStore& accounts_;

    RoomRegistry rooms_;
    ConnectionRegistry connections_;
    SessionStore sessions_;
    LobbyCoordinator lobby_;
    std::vector<std::thread> tick_threads_;
    std::thread matchmaking_thread_;
    std::thread io_thread_;
    std::atomic<bool> running_{ false };

    WsServer ws_server_;

    uint16_t port_{ 0 };
    bool started_{ false };
    bool asio_initialized_{ false };
};
