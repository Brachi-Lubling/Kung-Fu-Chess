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

// websocketpp's handshake helpers (md5/sha1/frame) trip MSVC's C4267 under our warning
// level; not our code to fix, so silence it just for the vendor headers (MSVC ties
// template warning state to the definition site, so this covers instantiations pulled in
// from WebSocketGameGateway.cpp too). See GameServer.h for the server-side equivalent.
#pragma warning(push, 0)
#include <websocketpp/client.hpp>
#include <websocketpp/config/asio_no_tls_client.hpp>
#pragma warning(pop)

class AuthCommand;
class Command;
class LobbyCommand;

// GameGateway for networked play: connects to a server over WebSocket on its own io
// thread and forwards each Command (and, separately, each AuthCommand/LobbyCommand) as a
// text frame. Never throws or blocks the caller -- a failed connect or a mid-session
// disconnect just leaves is_connected() false and turns send()/send_auth()/send_lobby()
// into silent no-ops, so the UI degrades to an on-screen message instead of crashing.
// is_connected() is set from the websocket's own io thread (open/close/fail handlers) and
// polled from the render loop's thread, hence the atomic. Inbound frames are parsed on
// that same io thread: an AuthReply-shaped line updates latest_auth_reply_ (guarded by
// auth_mutex_); a LobbyReply-shaped line updates latest_lobby_reply_ (guarded by
// lobby_mutex_); anything else is tried as a GameSnapshot broadcast and updates
// latest_snapshot_ (guarded by snapshot_mutex_). Each piece of state gets its own mutex,
// mirroring GameServer's own mutex_-guarded state.
class WebSocketGameGateway : public GameGateway {
public:
    // path is the WS request resource (e.g. "/roomA") the server routes this
    // connection's room by; defaults to "" (no room), matching a plain
    // "ws://host:port" URI.
    WebSocketGameGateway(const std::string& host, uint16_t port, const std::string& path = "");
    ~WebSocketGameGateway() override;

    void send(const Command& command) override;

    // Same fire-and-forget posting as send(), for the separate auth wire vocabulary.
    void send_auth(const AuthCommand& command);

    // Same fire-and-forget posting as send(), for the separate lobby wire vocabulary.
    void send_lobby(const LobbyCommand& command);

    bool is_connected() const;

    // The most recently received broadcast snapshot, or nullopt if none has arrived yet.
    // Deliberately kept once received: a mid-session disconnect leaves this holding the
    // last snapshot rather than reverting to nullopt, so callers can keep rendering it.
    std::optional<GameSnapshot> latest_snapshot() const;

    // The most recently received auth reply, or nullopt if none has arrived yet. Same
    // keep-the-last-one policy as latest_snapshot().
    std::optional<AuthReply> latest_auth_reply() const;

    // The most recently received lobby reply, or nullopt if none has arrived yet. Same
    // keep-the-last-one policy as latest_snapshot().
    std::optional<LobbyReply> latest_lobby_reply() const;

private:
    using WsClient = websocketpp::client<websocketpp::config::asio_client>;

    WsClient client_;
    websocketpp::connection_hdl hdl_;
    std::thread io_thread_;
    std::atomic<bool> connected_{ false };
    std::atomic<bool> closed_{ false };

    mutable std::mutex snapshot_mutex_;
    std::optional<GameSnapshot> latest_snapshot_;

    mutable std::mutex auth_mutex_;
    std::optional<AuthReply> latest_auth_reply_;

    mutable std::mutex lobby_mutex_;
    std::optional<LobbyReply> latest_lobby_reply_;
};
