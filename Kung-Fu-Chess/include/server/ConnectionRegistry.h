#pragma once

#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#pragma warning(push, 0)
#include <websocketpp/common/connection_hdl.hpp>
#pragma warning(pop)

#include "server/GameRoom.h"

// Owns every open connection's identity and pre-room/session state behind its
// own lock: the hdl<->ConnectionId mapping and the Session each hdl carries
// (room_id/account_id). Direct parallel to RoomRegistry -- pure data, its own
// mutex, a narrow public API -- so GameServer never needs a lock of its own
// for this state.
class ConnectionRegistry {
public:
    // account_id is std::nullopt until AuthCommand/AuthReply authenticates this
    // connection; room_id is std::nullopt until a LobbyCommand assigns it.
    struct Session {
        std::optional<std::string> room_id;
        std::optional<int> account_id;
    };

    struct Connection {
        ConnectionId id;
        Session session;
    };

    struct ClosedConnection {
        ConnectionId id;
        std::optional<std::string> room_id; // what to tell that room to drop, if any
    };

    // Registers hdl as a freshly-opened connection with an empty session,
    // minting and returning a fresh ConnectionId.
    ConnectionId open(websocketpp::connection_hdl hdl);

    // Unregisters hdl, returning its id and last-known room_id (so the caller
    // can tell that room to drop this connection's membership). Safe,
    // returns std::nullopt, if hdl was never registered or already closed.
    std::optional<ClosedConnection> close(websocketpp::connection_hdl hdl);

    // hdl's current {id, session}, or std::nullopt if hdl isn't open.
    std::optional<Connection> find(websocketpp::connection_hdl hdl) const;

    // No-op if hdl isn't currently open.
    void set_account_id(websocketpp::connection_hdl hdl, int account_id);
    void set_room_id(websocketpp::connection_hdl hdl, const std::string& room_id);

    // The hdl currently mapped to id, or std::nullopt if id's connection has
    // since closed.
    std::optional<websocketpp::connection_hdl> hdl_for(ConnectionId id) const;

    // The hdl of the open connection whose session's account_id is account_id,
    // or std::nullopt if none is currently open.
    std::optional<websocketpp::connection_hdl> hdl_for_account(int account_id) const;

private:
    struct Entry {
        ConnectionId id;
        Session session;
    };
    using ConnectionMap = std::map<websocketpp::connection_hdl, Entry, std::owner_less<websocketpp::connection_hdl>>;

    mutable std::mutex mutex_;
    ConnectionMap connections_;
    std::unordered_map<ConnectionId, websocketpp::connection_hdl> id_to_hdl_;
    ConnectionId next_connection_id_{ 0 };
};
