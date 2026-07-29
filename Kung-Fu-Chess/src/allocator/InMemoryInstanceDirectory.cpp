#include "allocator/InMemoryInstanceDirectory.h"

void InMemoryInstanceDirectory::report_heartbeat(const std::string& instance_id, const std::string& host,
                                                  uint16_t port, int active_rooms) {
    std::lock_guard<std::mutex> lock(mutex_);
    loads_[instance_id] = InstanceLoad{ instance_id, active_rooms, host, port };
}

std::vector<InstanceLoad> InMemoryInstanceDirectory::live_instances() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<InstanceLoad> instances;
    instances.reserve(loads_.size());
    for (const auto& entry : loads_) {
        instances.push_back(entry.second);
    }
    return instances;
}
