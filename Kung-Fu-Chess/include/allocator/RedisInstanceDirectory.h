#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "allocator/InstanceDirectory.h"

struct redisContext;

class RedisInstanceDirectory : public InstanceDirectory {
public:
    RedisInstanceDirectory(const std::string& host, int port);
    ~RedisInstanceDirectory() override;

    void report_heartbeat(const std::string& instance_id, const std::string& host, uint16_t port,
                           int active_rooms) override;

    std::vector<InstanceLoad> live_instances() const override;

private:
    redisContext* ctx_;
    mutable std::mutex mutex_;
};
