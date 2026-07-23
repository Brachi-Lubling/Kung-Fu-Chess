#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>

// websocketpp's handshake helpers (md5/sha1/frame) trip MSVC's C4267 under
// our warning level; not our code to fix, so silence it just for the vendor
// headers (MSVC ties template warning state to the definition site, so this
// covers instantiations pulled in from GameServer.cpp too).
#pragma warning(push, 0)
#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>
#pragma warning(pop)

#include "GameEngine.h"
#include "GameRoom.h"
#include "GameSnapshot.h"
#include "Parser.h"

// Router over N independent GameRooms, one per room_id, plus a real
// WebSocket transport: each connection is routed to a room by its request
// path (via RoomIdUtils::from_resource), broadcasts that room's JSON
// snapshot to it after every tick, and forwards each inbound text message to
// that room's apply_command (same malformed-input policy as
// ClientCommand::apply). A connection whose path doesn't map to a room id
// stays open but is never routed to or broadcast to. mutex_ guards rooms_
// as well as connection_room_ (the WebSocket transport-level state), so the
// tick thread, the io thread, and a caller thread can safely share one
// GameServer.
class GameServer {
public:
    static constexpr int kTickMs = 16;

    using BoardFactory = std::function<Board()>;

    explicit GameServer(BoardFactory board_factory = &Parser::standard_starting_board,
                         long long move_ms_per_cell = GameEngine::kDefaultMoveMsPerCell);
    ~GameServer();

    // Advances the game clock for every room; the only way time moves forward.
    void tick(int milliseconds);

    // Applies a click/jump line via ClientCommand to the room room_id, creating
    // it (via board_factory_) if it doesn't exist yet. Malformed or
    // non-click/jump lines (e.g. "wait") are silently ignored, same policy as
    // ClientCommand::apply.
    void apply_command(const std::string& room_id, const std::string& line);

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
    void run_tick_loop();

    // Sends payload to every currently-open connection routed to room_id.
    void broadcast(const std::string& room_id, const std::string& payload);

    // Looks up room_id in rooms_, creating it via board_factory_ if absent.
    // Caller must already hold mutex_.
    GameRoom& get_or_create_room(const std::string& room_id);

    using WsServer = websocketpp::server<websocketpp::config::asio>;

    BoardFactory board_factory_;
    long long move_ms_per_cell_;

    std::unordered_map<std::string, std::unique_ptr<GameRoom>> rooms_;
    mutable std::mutex mutex_;
    std::thread tick_thread_;
    std::thread io_thread_;
    std::atomic<bool> running_{ false };

    WsServer ws_server_;
    // Each open connection's room id, assigned from its request path at open
    // time. A connection absent here has no room (invalid/empty path) and is
    // never routed to or broadcast to.
    std::map<websocketpp::connection_hdl, std::string, std::owner_less<websocketpp::connection_hdl>> connection_room_;
    uint16_t port_{ 0 };
    bool started_{ false };
};
