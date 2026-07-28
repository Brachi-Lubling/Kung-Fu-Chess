#pragma once

#include <map>
#include <mutex>
#include <optional>
#include <unordered_map>

#pragma warning(push, 0)
#include <websocketpp/common/connection_hdl.hpp>
#pragma warning(pop)

#include "server/ConnectionId.h"

class ConnectionRegistry {
public:
    ConnectionId open(websocketpp::connection_hdl hdl);

    std::optional<ConnectionId> close(websocketpp::connection_hdl hdl);

    std::optional<ConnectionId> id_for(websocketpp::connection_hdl hdl) const;

    std::optional<websocketpp::connection_hdl> hdl_for(ConnectionId id) const;

private:
    using ConnectionMap = std::map<websocketpp::connection_hdl, ConnectionId, std::owner_less<websocketpp::connection_hdl>>;

    mutable std::mutex mutex_;
    ConnectionMap connections_;
    std::unordered_map<ConnectionId, websocketpp::connection_hdl> id_to_hdl_;
    ConnectionId next_connection_id_{ 0 };
};
