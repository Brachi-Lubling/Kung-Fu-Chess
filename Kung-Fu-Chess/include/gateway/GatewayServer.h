#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "Constants.h"
#include "allocator/InstanceDirectory.h"
#include "gateway/GatewayRoutingTable.h"
#include "wire/ConnectionId.h"

class GatewayServer {
public:
    using ForwardFn = std::function<void(const std::string& instance_id, ConnectionId connection_id,
                                          const std::string& line)>;
    using DeliverFn = std::function<void(ConnectionId connection_id, const std::string& line)>;

    GatewayServer(InstanceDirectory& instances, ForwardFn forward, DeliverFn deliver,
                  int capacity_per_instance = constants::kCapacityPerInstance);

    void handle_client_line(ConnectionId id, const std::string& line);

    void handle_shard_reply(const std::string& from_instance_id, ConnectionId connection_id,
                             const std::string& line);

    void handle_client_disconnect(ConnectionId id);

private:
    std::optional<std::string> resolve_redirect_target(const std::string& host, uint16_t port) const;

    InstanceDirectory& instances_;
    ForwardFn forward_;
    DeliverFn deliver_;
    int capacity_per_instance_;
    GatewayRoutingTable routes_;
};
