#include "server/SessionStore.h"

void SessionStore::open(ConnectionId id) {
    std::lock_guard<std::mutex> lock(mutex_);
    sessions_[id] = Session{};
}

std::optional<Session> SessionStore::close(ConnectionId id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = sessions_.find(id);
    if (it == sessions_.end()) {
        return std::nullopt;
    }
    Session closed = it->second;
    if (closed.account_id.has_value()) {
        auto account_it = account_to_id_.find(*closed.account_id);
        if (account_it != account_to_id_.end() && account_it->second == id) {
            account_to_id_.erase(account_it);
        }
    }
    sessions_.erase(it);
    return closed;
}

std::optional<Session> SessionStore::find(ConnectionId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = sessions_.find(id);
    if (it == sessions_.end()) {
        return std::nullopt;
    }
    return it->second;
}

void SessionStore::set_account_id(ConnectionId id, int account_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = sessions_.find(id);
    if (it == sessions_.end()) {
        return;
    }
    if (it->second.account_id.has_value()) {
        auto old_account_it = account_to_id_.find(*it->second.account_id);
        if (old_account_it != account_to_id_.end() && old_account_it->second == id) {
            account_to_id_.erase(old_account_it);
        }
    }
    it->second.account_id = account_id;
    account_to_id_[account_id] = id;
}

void SessionStore::set_room_id(ConnectionId id, const std::string& room_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = sessions_.find(id);
    if (it != sessions_.end()) {
        it->second.room_id = room_id;
    }
}

std::optional<ConnectionId> SessionStore::id_for_account(int account_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = account_to_id_.find(account_id);
    if (it == account_to_id_.end()) {
        return std::nullopt;
    }
    return it->second;
}
