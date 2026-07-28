#include "server/ConnectionRegistry.h"

ConnectionId ConnectionRegistry::open(websocketpp::connection_hdl hdl) {
    std::lock_guard<std::mutex> lock(mutex_);
    const ConnectionId id = next_connection_id_++;
    connections_[hdl] = id;
    id_to_hdl_[id] = hdl;
    return id;
}

std::optional<ConnectionId> ConnectionRegistry::close(websocketpp::connection_hdl hdl) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = connections_.find(hdl);
    if (it == connections_.end()) {
        return std::nullopt;
    }
    const ConnectionId id = it->second;
    id_to_hdl_.erase(id);
    connections_.erase(it);
    return id;
}

std::optional<ConnectionId> ConnectionRegistry::id_for(websocketpp::connection_hdl hdl) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = connections_.find(hdl);
    if (it == connections_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::optional<websocketpp::connection_hdl> ConnectionRegistry::hdl_for(ConnectionId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = id_to_hdl_.find(id);
    if (it == id_to_hdl_.end()) {
        return std::nullopt;
    }
    return it->second;
}
