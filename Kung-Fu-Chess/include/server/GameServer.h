#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

// websocketpp's handshake helpers (md5/sha1/frame) trip MSVC's C4267 under
// our warning level; not our code to fix, so silence it just for the vendor
// headers (MSVC ties template warning state to the definition site, so this
// covers instantiations pulled in from GameServer.cpp too).
#pragma warning(push, 0)
#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>
#pragma warning(pop)

#include "auth/AccountStore.h"
#include "Constants.h"
#include "engine/GameEngine.h"
#include "lobby/LobbyCoordinator.h"
#include "server/ConnectionRegistry.h"
#include "server/GameRoom.h"
#include "engine/GameSnapshot.h"
#include "protocol/Parser.h"
#include "server/RoomRegistry.h"
#include "board/Types.h"

// Owns the WebSocket transport and is the sole place that wires a real
// connection event -- open, close, message, or a scheduled tick -- to
// whichever collaborator owns the state needed to handle it. Holds no domain
// state of its own: sessions live in connections_ (a ConnectionRegistry),
// rooms in rooms_ (a RoomRegistry), and lobby/matchmaking coordination in
// lobby_ (a LobbyCoordinator) -- each manages its own locking internally, so
// GameServer needs no lock of its own.

class GameServer {
public:
    using BoardFactory = std::function<Board()>;

    // accounts_db_path is required (no default): a real server must always be told a
    // real, persistent file path, so callers can't accidentally default into an
    // in-memory store that silently loses every account on restart. Tests pass
    // ":memory:" (SQLite's dedicated in-memory path) explicitly.
    explicit GameServer(std::string accounts_db_path,
                         BoardFactory board_factory = &Parser::standard_starting_board,
                         long long move_ms_per_cell = GameEngine::kDefaultMoveMsPerCell);
    ~GameServer();

    // Advances the game clock for every room; the only way time moves forward.
    void tick(int milliseconds);

    // Applies a click/jump line via ClientCommand to the room room_id, creating
    // it (via board_factory_) if it doesn't exist yet. Malformed or
    // non-click/jump lines (e.g. "wait") are silently ignored, same policy as
    // ClientCommand::apply. acting_color defaults to white; this direct API
    // bypasses the login/seat-claiming that a real WS connection goes through
    // (see the message handler), so callers (tests, embedders) that care
    // about a specific color pass it explicitly.
    void apply_command(const std::string& room_id, const std::string& line, Color acting_color = Color::w);

    // Returns room_id's snapshot, or std::nullopt if no such room exists.
    // Unlike apply_command, this never creates a room.
    std::optional<GameSnapshot> snapshot(const std::string& room_id) const;

    // Starts listening on port (0 = let the OS pick a free port) and spawns
    // the tick thread and the io thread. No-op if already running. Calling
    // start() again after stop() is untested and not currently supported.
    void start(uint16_t port);

    // The actual bound port; only meaningful after start() has returned.
    uint16_t port() const;

    // Stops accepting connections, closes the websocket server, and joins
    // both the tick thread and the io thread. Idempotent; safe if never
    // started. Not safe to call concurrently with itself or the destructor
    // from another thread (would double-join); GameServer has one owner.
    void stop();

private:
    // Every kServerTickMs, ticks, snapshots, and broadcasts only the rooms rooms_
    // currently assigns to partition_index -- never touches any other partition, so
    // N of these running on N threads never contend over room state.
    void run_partition_tick_loop(size_t partition_index);

    // Periodically ticks lobby_'s matchmaking wait-clock and times out the sole
    // waiter past kMatchmakingTimeoutSeconds. Runs on its own thread since this is
    // session-level state, unrelated to any specific room.
    void run_matchmaking_loop();

    // Sends payload to every currently-open connection routed to room_id.
    void broadcast(const std::string& room_id, const std::string& payload);

    // Sends payload to a single connection. Safe to call from any thread --
    // touches only ws_server_, which locks its own per-connection write state
    // internally.
    void send_to(websocketpp::connection_hdl hdl, const std::string& payload);

    using WsServer = websocketpp::server<websocketpp::config::asio>;

    // One-time ws_server_ setup (asio init, log channels). Called from start(), before
    // any handler is installed.
    void configure_ws_server();

    // Wires ws_server_'s open/close/message handlers to on_open/on_close/on_message.
    void install_handlers();

    void on_open(websocketpp::connection_hdl hdl);
    void on_close(websocketpp::connection_hdl hdl);

    // Routes one inbound line for hdl: auth commands (see AuthCommand), then --
    // if authenticated and still roomless -- lobby commands (see LobbyCommand, via
    // lobby_), then, once account_id and room_id are both set, forwards the line
    // as-is to that room's apply_command.
    void on_message(websocketpp::connection_hdl hdl, WsServer::message_ptr msg);

    // If line parses as an AuthCommand, applies it (replying ok/fail, and recording
    // the new account_id in connections_ on success) and returns true. Returns
    // false, doing nothing, if line isn't an auth command.
    bool try_handle_auth(websocketpp::connection_hdl hdl, bool already_logged_in, const std::string& line);

    BoardFactory board_factory_;
    long long move_ms_per_cell_;
    AccountStore accounts_;

    RoomRegistry rooms_;
    ConnectionRegistry connections_;
    LobbyCoordinator lobby_;
    std::vector<std::thread> tick_threads_;
    std::thread matchmaking_thread_;
    std::thread io_thread_;
    std::atomic<bool> running_{ false };

    WsServer ws_server_;

    uint16_t port_{ 0 };
    bool started_{ false };
};
