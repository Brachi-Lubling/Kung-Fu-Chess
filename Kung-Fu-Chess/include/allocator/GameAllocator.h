#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct InstanceLoad {
    std::string instance_id;
    int active_rooms;
    std::string host;
    uint16_t port;
};

class GameAllocator {
public:
    static std::optional<std::string> choose_instance(
        const std::vector<InstanceLoad>& live_instances, int capacity_per_instance);
};
