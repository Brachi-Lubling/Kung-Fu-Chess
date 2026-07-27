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

class ConnectionRegistry {
public:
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
        std::optional<std::string> room_id;
    };

    ConnectionId open(websocketpp::connection_hdl hdl);

    std::optional<ClosedConnection> close(websocketpp::connection_hdl hdl);

    std::optional<Connection> find(websocketpp::connection_hdl hdl) const;

    void set_account_id(websocketpp::connection_hdl hdl, int account_id);
    void set_room_id(websocketpp::connection_hdl hdl, const std::string& room_id);

    std::optional<websocketpp::connection_hdl> hdl_for(ConnectionId id) const;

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
    std::unordered_map<int, websocketpp::connection_hdl> account_to_hdl_;
    ConnectionId next_connection_id_{ 0 };
};
