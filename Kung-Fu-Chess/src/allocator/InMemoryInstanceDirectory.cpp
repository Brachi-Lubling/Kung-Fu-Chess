#include "allocator/InMemoryInstanceDirectory.h"

void InMemoryInstanceDirectory::report_heartbeat(const std::string& instance_id, int active_rooms) {
    std::lock_guard<std::mutex> lock(mutex_);
    loads_[instance_id] = active_rooms;
}

std::vector<InstanceLoad> InMemoryInstanceDirectory::live_instances() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<InstanceLoad> instances;
    instances.reserve(loads_.size());
    for (const auto& entry : loads_) {
        instances.push_back(InstanceLoad{ entry.first, entry.second });
    }
    return instances;
}
