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
    if (it->second.session.account_id.has_value()) {
        auto account_it = account_to_id_.find(*it->second.session.account_id);
        if (account_it != account_to_id_.end() && account_it->second == closed.id) {
            account_to_id_.erase(account_it);
        }
    }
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
        if (it->second.session.account_id.has_value()) {
            auto old_account_it = account_to_id_.find(*it->second.session.account_id);
            if (old_account_it != account_to_id_.end() && old_account_it->second == it->second.id) {
                account_to_id_.erase(old_account_it);
            }
        }
        it->second.session.account_id = account_id;
        account_to_id_[account_id] = it->second.id;
    }
}

void ConnectionRegistry::set_room_id(ConnectionId id, const std::string& room_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto hdl_it = id_to_hdl_.find(id);
    if (hdl_it == id_to_hdl_.end()) {
        return;
    }
    auto it = connections_.find(hdl_it->second);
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

std::optional<ConnectionId> ConnectionRegistry::id_for_account(int account_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = account_to_id_.find(account_id);
    if (it == account_to_id_.end()) {
        return std::nullopt;
    }
    return it->second;
}
