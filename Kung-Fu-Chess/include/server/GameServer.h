#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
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
#include "server/GameRoom.h"
#include "engine/GameSnapshot.h"
#include "lobby/MatchmakingQueue.h"
#include "protocol/Parser.h"
#include "server/RoomRegistry.h"
#include "board/Types.h"

// Router over N independent GameRooms, one per room_id, plus a real
// WebSocket transport. A connection starts out roomless; it must
// authenticate (see AuthCommand/AuthReply) and then send a lobby intent (see
// LobbyCommand) -- "play" to be paired by matchmaking_ into a new room with a
// server-assigned color, or "watch <code>" to join an existing room as a
// color-less spectator -- before it's routed to any room. Once assigned, a
// connection's inbound text messages forward to that room's apply_command
// (same malformed-input policy as ClientCommand::apply) on behalf of its
// assigned color, and it receives that room's JSON snapshot broadcast after
// every tick. session_mutex_ guards connection_info_ (the WebSocket
// transport-level state), hdl_to_id_/id_to_hdl_, and
// matchmaking_/waiting_account_id_ -- the pre-room, session-level state --
// so the tick thread, the io thread, and a caller thread can safely share
// one GameServer. rooms_ (a RoomRegistry) manages its own locking internally,
// per room partition, and needs no external lock.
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

    // Periodically ticks matchmaking_'s wait-clock and times out the sole waiter
    // past kMatchmakingTimeoutSeconds. Runs on its own thread since this is
    // session-level state, unrelated to any specific room.
    void run_matchmaking_loop();

    // Sends payload to every currently-open connection routed to room_id.
    void broadcast(const std::string& room_id, const std::string& payload);

    // Sends payload to a single connection. Safe to call with or without holding
    // session_mutex_ -- touches only ws_server_, which locks its own per-connection
    // write state internally.
    void send_to(websocketpp::connection_hdl hdl, const std::string& payload);

    using WsServer = websocketpp::server<websocketpp::config::asio>;

    // Per-connection state. room_id is std::nullopt until a lobby command (see
    // LobbyCommand) assigns it -- either a matched "play" or a successful "watch".
    // account_id is std::nullopt until this connection authenticates (see
    // AuthCommand/AuthReply).
    struct Session {
        std::optional<std::string> room_id;
        std::optional<int> account_id;
    };

    using ConnectionMap = std::map<websocketpp::connection_hdl, Session, std::owner_less<websocketpp::connection_hdl>>;

    // Returns an iterator to the open connection whose Session::account_id is
    // account_id, or connection_info_.end() if none is currently open. Caller must
    // already hold session_mutex_.
    ConnectionMap::iterator find_connection_by_account(int account_id);

    // Applies a "play" LobbyCommand for hdl (info is its own, not-yet-room-assigned
    // Session): enqueues its account into matchmaking_, and either pairs it with
    // the previously-waiting connection (assigning both a room and a color, and
    // replying "matched" to both) or records it as the new sole waiter (replying
    // "searching"). Caller must already hold session_mutex_.
    void handle_play(websocketpp::connection_hdl hdl, Session& info);

    // Applies a "watch <room_code>" LobbyCommand for hdl. room_code is looked up but
    // never created (a spectator can't fabricate a room by typing a wrong code); on a
    // hit, info is assigned that room with no color (spectator) and hdl is replied to
    // with the room's current seat occupancy. Caller must already hold session_mutex_.
    void handle_watch(websocketpp::connection_hdl hdl, Session& info, const std::string& room_code);

    // One-time ws_server_ setup (asio init, log channels). Called from start(), before
    // any handler is installed.
    void configure_ws_server();

    // Wires ws_server_'s open/close/message handlers to on_open/on_close/on_message.
    void install_handlers();

    void on_open(websocketpp::connection_hdl hdl);
    void on_close(websocketpp::connection_hdl hdl);

    // Routes one inbound line for hdl: auth commands (see AuthCommand), then --
    // if authenticated and still roomless -- lobby commands (see LobbyCommand),
    // then, once account_id and room_id are both set, forwards the line as-is
    // to that room's apply_command.
    void on_message(websocketpp::connection_hdl hdl, WsServer::message_ptr msg);

    // If line parses as an AuthCommand, applies it (replying ok/fail, and setting
    // info.account_id on success) and returns true. Returns false, doing nothing,
    // if line isn't an auth command. Caller must already hold session_mutex_.
    bool try_handle_auth(websocketpp::connection_hdl hdl, Session& info, const std::string& line);

    // If line parses as a LobbyCommand, dispatches it to handle_play/handle_watch
    // and returns true. Returns false, doing nothing, if line isn't a lobby command.
    // Caller must already hold session_mutex_.
    bool try_handle_lobby(websocketpp::connection_hdl hdl, Session& info, const std::string& line);

    BoardFactory board_factory_;
    long long move_ms_per_cell_;
    AccountStore accounts_;

    RoomRegistry rooms_;
    mutable std::mutex session_mutex_;
    std::vector<std::thread> tick_threads_;
    std::thread matchmaking_thread_;
    std::thread io_thread_;
    std::atomic<bool> running_{ false };

    MatchmakingQueue matchmaking_;
    // The account_id of the sole "play" waiter server-wide, if any -- mirrors
    // MatchmakingQueue::waiting_'s own "always 0 or 1" invariant, since a 2nd enqueue()
    // always immediately pairs. Needed to find that connection again (by account_id;
    // see connection_info_) once a 2nd player arrives or the wait times out.
    std::optional<int> waiting_account_id_;

    WsServer ws_server_;
    // Each open connection's state (see Session above), keyed by
    // handle. Every connection is tracked here from the moment it opens.
    ConnectionMap connection_info_;

    // Translate between the transport-level connection_hdl and the ConnectionId
    // that GameRoom/RoomRegistry-adjacent code (broadcast target resolution,
    // on_message's apply_command routing) uses. Populated in on_open/on_close
    // alongside connection_info_.
    std::map<websocketpp::connection_hdl, ConnectionId, std::owner_less<websocketpp::connection_hdl>> hdl_to_id_;
    std::unordered_map<ConnectionId, websocketpp::connection_hdl> id_to_hdl_;
    ConnectionId next_connection_id_{ 0 };

    uint16_t port_{ 0 };
    bool started_{ false };
};
