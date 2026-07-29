#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "allocator/GameAllocator.h"

class InstanceDirectory {
public:
    InstanceDirectory() = default;
    virtual ~InstanceDirectory() = default;

    InstanceDirectory(const InstanceDirectory&) = delete;
    InstanceDirectory& operator=(const InstanceDirectory&) = delete;

    virtual void report_heartbeat(const std::string& instance_id, const std::string& host, uint16_t port,
                                   int active_rooms) = 0;

    virtual std::vector<InstanceLoad> live_instances() const = 0;
};
