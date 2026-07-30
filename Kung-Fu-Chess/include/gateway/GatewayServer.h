#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "Constants.h"
#include "allocator/InstanceDirectory.h"
#include "gateway/GatewayRoutingTable.h"
#include "server/ConnectionId.h"

// The Gateway's transport-agnostic routing core -- never touches a socket or Redis
// directly, so it's fully unit-testable with fakes (see GatewayServerTests.cpp). The
// real kfc_gateway executable wires ForwardFn to RedisPubSubChannel::publish and
// DeliverFn to an actual client send, exactly like GameServer's own DI seams.
class GatewayServer {
public:
    // Forwards a line to the given Shard instance's command channel.
    using ForwardFn = std::function<void(const std::string& instance_id, ConnectionId connection_id,
                                          const std::string& line)>;
    // Delivers a line down to the actual client connection.
    using DeliverFn = std::function<void(ConnectionId connection_id, const std::string& line)>;

    GatewayServer(InstanceDirectory& instances, ForwardFn forward, DeliverFn deliver,
                  int capacity_per_instance = constants::kCapacityPerInstance);

    // A line arrived from a client connection. Picks a live Shard instance for a
    // not-yet-routed connection (via GameAllocator::choose_instance), then forwards.
    void handle_client_line(ConnectionId id, const std::string& line);

    // A reply envelope arrived from a Shard instance. Intercepts LobbyReply::redirect
    // internally -- re-routes the connection and sends LobbyCommand::resume to the
    // target instance -- instead of ever relaying a redirect to the client; everything
    // else is delivered to the client unchanged.
    void handle_shard_reply(const std::string& from_instance_id, ConnectionId connection_id,
                             const std::string& line);

    // A client connection closed. Forwards the disconnect sentinel to whichever
    // instance currently owns the connection, then forgets its route.
    void handle_client_disconnect(ConnectionId id);

private:
    std::optional<std::string> resolve_redirect_target(const std::string& host, uint16_t port) const;

    InstanceDirectory& instances_;
    ForwardFn forward_;
    DeliverFn deliver_;
    int capacity_per_instance_;
    GatewayRoutingTable routes_;
};
