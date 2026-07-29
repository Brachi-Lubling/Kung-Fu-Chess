#pragma once

#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "allocator/InstanceDirectory.h"

class InMemoryInstanceDirectory : public InstanceDirectory {
public:
    void report_heartbeat(const std::string& instance_id, int active_rooms) override;

    std::vector<InstanceLoad> live_instances() const override;

private:
    std::unordered_map<std::string, int> loads_;
    mutable std::mutex mutex_;
};
