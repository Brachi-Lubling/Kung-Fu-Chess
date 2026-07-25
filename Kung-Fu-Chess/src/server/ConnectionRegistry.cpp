#include "server/ConnectionRegistry.h"

ConnectionId ConnectionRegistry::open(websocketpp::connection_hdl hdl) {
    std::lock_guard<std::mutex> lock(mutex_);
    const ConnectionId id = next_connection_id_++;
    connections_[hdl] = Entry{ id, Session{} };
    id_to_hdl_[id] = hdl;
    return id;
}

std::optional<ConnectionRegistry::ClosedConnection> ConnectionRegistry::close(websocketpp::connection_hdl hdl) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = connections_.find(hdl);
    if (it == connections_.end()) {
        return std::nullopt;
    }
    ClosedConnection closed{ it->second.id, it->second.session.room_id };
    id_to_hdl_.erase(closed.id);
    connections_.erase(it);
    return closed;
}

std::optional<ConnectionRegistry::Connection> ConnectionRegistry::find(websocketpp::connection_hdl hdl) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = connections_.find(hdl);
    if (it == connections_.end()) {
        return std::nullopt;
    }
    return Connection{ it->second.id, it->second.session };
}

void ConnectionRegistry::set_account_id(websocketpp::connection_hdl hdl, int account_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = connections_.find(hdl);
    if (it != connections_.end()) {
        it->second.session.account_id = account_id;
    }
}

void ConnectionRegistry::set_room_id(websocketpp::connection_hdl hdl, const std::string& room_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = connections_.find(hdl);
    if (it != connections_.end()) {
        it->second.session.room_id = room_id;
    }
}

std::optional<websocketpp::connection_hdl> ConnectionRegistry::hdl_for(ConnectionId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = id_to_hdl_.find(id);
    if (it == id_to_hdl_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::optional<websocketpp::connection_hdl> ConnectionRegistry::hdl_for_account(int account_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = connections_.begin(); it != connections_.end(); ++it) {
        if (it->second.session.account_id == account_id) {
            return it->first;
        }
    }
    return std::nullopt;
}
