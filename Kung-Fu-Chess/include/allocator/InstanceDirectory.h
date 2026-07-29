#pragma once

#include <string>
#include <vector>

#include "allocator/GameAllocator.h"

class InstanceDirectory {
public:
    InstanceDirectory() = default;
    virtual ~InstanceDirectory() = default;

    InstanceDirectory(const InstanceDirectory&) = delete;
    InstanceDirectory& operator=(const InstanceDirectory&) = delete;

    virtual void report_heartbeat(const std::string& instance_id, int active_rooms) = 0;

    virtual std::vector<InstanceLoad> live_instances() const = 0;
};
