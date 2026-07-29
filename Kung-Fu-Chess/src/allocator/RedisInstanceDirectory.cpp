#include "allocator/RedisInstanceDirectory.h"

#include <cstdarg>
#include <stdexcept>

#include <hiredis/hiredis.h>

namespace {

constexpr int kHeartbeatTtlSeconds = 10;
const char* kLoadKey = "kfc:instance:load";

std::string heartbeat_key(const std::string& instance_id) {
    return "kfc:instance:heartbeat:" + instance_id;
}

redisReply* exec(redisContext* ctx, const char* format, ...) {
    va_list args;
    va_start(args, format);
    redisReply* reply = static_cast<redisReply*>(redisvCommand(ctx, format, args));
    va_end(args);

    if (reply == nullptr) {
        throw std::runtime_error("Redis command failed: " + std::string(ctx->errstr));
    }
    if (reply->type == REDIS_REPLY_ERROR) {
        const std::string message = reply->str ? reply->str : "unknown Redis error";
        freeReplyObject(reply);
        throw std::runtime_error("Redis command error: " + message);
    }
    return reply;
}

}

RedisInstanceDirectory::RedisInstanceDirectory(const std::string& host, int port) : ctx_(nullptr) {
    ctx_ = redisConnect(host.c_str(), port);
    if (ctx_ == nullptr || ctx_->err) {
        const std::string message = ctx_ ? ctx_->errstr : "failed to allocate redis context";
        if (ctx_) {
            redisFree(ctx_);
        }
        throw std::runtime_error("Failed to connect to Redis: " + message);
    }
}

RedisInstanceDirectory::~RedisInstanceDirectory() {
    redisFree(ctx_);
}

void RedisInstanceDirectory::report_heartbeat(const std::string& instance_id, int active_rooms) {
    std::lock_guard<std::mutex> lock(mutex_);

    const std::string key = heartbeat_key(instance_id);
    freeReplyObject(exec(ctx_, "SETEX %s %d 1", key.c_str(), kHeartbeatTtlSeconds));
    freeReplyObject(exec(ctx_, "HSET %s %s %d", kLoadKey, instance_id.c_str(), active_rooms));
}

std::vector<InstanceLoad> RedisInstanceDirectory::live_instances() const {
    std::lock_guard<std::mutex> lock(mutex_);

    redisReply* loads = exec(ctx_, "HGETALL %s", kLoadKey);

    std::vector<InstanceLoad> instances;
    for (size_t i = 0; i + 1 < loads->elements; i += 2) {
        const std::string instance_id = loads->element[i]->str;
        const int active_rooms = std::stoi(loads->element[i + 1]->str);

        const std::string key = heartbeat_key(instance_id);
        redisReply* exists = exec(ctx_, "EXISTS %s", key.c_str());
        const bool alive = exists->integer == 1;
        freeReplyObject(exists);

        if (alive) {
            instances.push_back(InstanceLoad{ instance_id, active_rooms });
        }
    }

    freeReplyObject(loads);
    return instances;
}
