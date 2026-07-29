#include "allocator/GameAllocator.h"

std::optional<std::string> GameAllocator::choose_instance(
    const std::vector<InstanceLoad>& live_instances, int capacity_per_instance) {
    for (const InstanceLoad& instance : live_instances) {
        if (instance.active_rooms < capacity_per_instance) {
            return instance.instance_id;
        }
    }
    return std::nullopt;
}
