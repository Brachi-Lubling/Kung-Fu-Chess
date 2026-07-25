#pragma once

#include <functional>
#include <mutex>
#include <optional>
#include <string>

#pragma warning(push, 0)
#include <websocketpp/common/connection_hdl.hpp>
#pragma warning(pop)

#include "lobby/MatchmakingQueue.h"
#include "server/ConnectionRegistry.h"
#include "server/RoomRegistry.h"

// Turns a connection's "play"/"watch" LobbyCommand into a room assignment (via
// rooms/connections) and the wire reply/replies to send (via send). Owns
// matchmaking_/waiting_account_id_ -- the pre-room, session-level matchmaking
// state -- behind its own lock, so GameServer needs no lock of its own for
// lobby/matchmaking. rooms/connections are owned by GameServer and must
// outlive this object.
class LobbyCoordinator {
public:
    using SendFn = std::function<void(websocketpp::connection_hdl, const std::string&)>;

    LobbyCoordinator(RoomRegistry& rooms, ConnectionRegistry& connections, SendFn send);

    // If line parses as a LobbyCommand, applies it (play or watch, replying via
    // send) and returns true. Returns false, doing nothing, if it isn't one.
    // account_id is hdl's already-authenticated session's account_id.
    bool try_handle(websocketpp::connection_hdl hdl, int account_id, const std::string& line);

    // Periodically called: advances matchmaking_'s wait-clock and times out the
    // sole waiter past kMatchmakingTimeoutSeconds, replying "timeout" via send.
    void tick(int milliseconds);

private:
    void handle_play(websocketpp::connection_hdl hdl, int account_id);
    void handle_watch(websocketpp::connection_hdl hdl, int account_id, const std::string& room_code);

    RoomRegistry& rooms_;
    ConnectionRegistry& connections_;
    SendFn send_;

    mutable std::mutex mutex_;
    MatchmakingQueue matchmaking_;
    // The account_id of the sole "play" waiter server-wide, if any -- see
    // GameServer's former waiting_account_id_ for the same invariant.
    std::optional<int> waiting_account_id_;
};
