#include "server/ConnectionRegistry.h"

namespace {

bool same_hdl(const websocketpp::connection_hdl& a, const websocketpp::connection_hdl& b) {
    return !a.owner_before(b) && !b.owner_before(a);
}

}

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
        auto account_it = account_to_hdl_.find(*it->second.session.account_id);
        if (account_it != account_to_hdl_.end() && same_hdl(account_it->second, hdl)) {
            account_to_hdl_.erase(account_it);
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
            auto old_account_it = account_to_hdl_.find(*it->second.session.account_id);
            if (old_account_it != account_to_hdl_.end() && same_hdl(old_account_it->second, hdl)) {
                account_to_hdl_.erase(old_account_it);
            }
        }
        it->second.session.account_id = account_id;
        account_to_hdl_[account_id] = hdl;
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
    auto it = account_to_hdl_.find(account_id);
    if (it == account_to_hdl_.end()) {
        return std::nullopt;
    }
    return it->second;
}
