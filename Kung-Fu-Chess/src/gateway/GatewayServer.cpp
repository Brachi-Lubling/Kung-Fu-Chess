#include "gateway/GatewayServer.h"

#include "allocator/GameAllocator.h"
#include "lobby/LobbyCommand.h"
#include "lobby/LobbyReply.h"

GatewayServer::GatewayServer(InstanceDirectory& instances, ForwardFn forward, DeliverFn deliver,
                              int capacity_per_instance)
    : instances_(instances), forward_(std::move(forward)), deliver_(std::move(deliver)),
      capacity_per_instance_(capacity_per_instance) {
}

void GatewayServer::handle_client_line(ConnectionId id, const std::string& line) {
    std::optional<std::string> instance_id = routes_.instance_for(id);
    if (!instance_id) {
        instance_id = GameAllocator::choose_instance(instances_.live_instances(), capacity_per_instance_);
        if (!instance_id) {
            return;
        }
        routes_.route_to(id, *instance_id);
    }
    forward_(*instance_id, id, line);
}

void GatewayServer::handle_shard_reply(const std::string& from_instance_id, ConnectionId connection_id,
                                        const std::string& line) {
    // A reply from an instance this connection is no longer routed to is stale --
    // e.g. arriving late after a redirect already moved the connection elsewhere.
    if (routes_.instance_for(connection_id) != from_instance_id) {
        return;
    }

    std::optional<LobbyReply> reply = LobbyReply::from_line(line);
    if (reply && reply->kind() == LobbyReply::Kind::redirect) {
        std::optional<std::string> target = resolve_redirect_target(*reply->host(), *reply->port());
        if (target) {
            routes_.route_to(connection_id, *target);
            forward_(*target, connection_id, LobbyCommand::resume(*reply->room_code()).to_line());
            return;
        }
    }
    deliver_(connection_id, line);
}

void GatewayServer::handle_client_disconnect(ConnectionId id) {
    std::optional<std::string> instance_id = routes_.instance_for(id);
    if (instance_id) {
        forward_(*instance_id, id, constants::kDisconnectSentinel);
    }
    routes_.close(id);
}

std::optional<std::string> GatewayServer::resolve_redirect_target(const std::string& host, uint16_t port) const {
    for (const InstanceLoad& load : instances_.live_instances()) {
        if (load.host == host && load.port == port) {
            return load.instance_id;
        }
    }
    return std::nullopt;
}
