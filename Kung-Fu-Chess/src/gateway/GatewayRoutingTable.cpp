#include "gateway/GatewayRoutingTable.h"

void GatewayRoutingTable::route_to(ConnectionId id, const std::string& instance_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    routes_[id] = instance_id;
}

std::optional<std::string> GatewayRoutingTable::instance_for(ConnectionId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = routes_.find(id);
    if (it == routes_.end()) {
        return std::nullopt;
    }
    return it->second;
}

void GatewayRoutingTable::close(ConnectionId id) {
    std::lock_guard<std::mutex> lock(mutex_);
    routes_.erase(id);
}
