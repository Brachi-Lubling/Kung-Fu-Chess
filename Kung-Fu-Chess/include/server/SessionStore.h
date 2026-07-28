#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include "server/ConnectionId.h"

struct Session {
    std::optional<std::string> room_id;
    std::optional<int> account_id;
};

class SessionStore {
public:
    void open(ConnectionId id);

    std::optional<Session> close(ConnectionId id);

    std::optional<Session> find(ConnectionId id) const;

    void set_account_id(ConnectionId id, int account_id);
    void set_room_id(ConnectionId id, const std::string& room_id);

    std::optional<ConnectionId> id_for_account(int account_id) const;

private:
    mutable std::mutex mutex_;
    std::unordered_map<ConnectionId, Session> sessions_;
    std::unordered_map<int, ConnectionId> account_to_id_;
};
