#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include "server/ConnectionId.h"

// Gateway-side routing state: which Shard instance currently owns a connection's
// commands. Separate from the Shard's own SessionStore (room_id/account_id) -- this
// class only ever answers "where do I forward this connection's next line," and gets
// repointed when a Shard hands a connection off to another instance (redirect/resume).
class GatewayRoutingTable {
public:
    void route_to(ConnectionId id, const std::string& instance_id);

    std::optional<std::string> instance_for(ConnectionId id) const;

    void close(ConnectionId id);

private:
    mutable std::mutex mutex_;
    std::unordered_map<ConnectionId, std::string> routes_;
};
