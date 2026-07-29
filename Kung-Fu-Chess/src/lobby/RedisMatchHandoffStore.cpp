#include "lobby/RedisMatchHandoffStore.h"

#include <cstdarg>
#include <stdexcept>

#include <hiredis/hiredis.h>

#include "Constants.h"

namespace {

std::string handoff_key(const std::string& room_code) {
    return "kfc:match_handoff:" + room_code;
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

RedisMatchHandoffStore::RedisMatchHandoffStore(const std::string& host, int port) : ctx_(nullptr) {
    ctx_ = redisConnect(host.c_str(), port);
    if (ctx_ == nullptr || ctx_->err) {
        const std::string message = ctx_ ? ctx_->errstr : "failed to allocate redis context";
        if (ctx_) {
            redisFree(ctx_);
        }
        throw std::runtime_error("Failed to connect to Redis: " + message);
    }
}

RedisMatchHandoffStore::~RedisMatchHandoffStore() {
    redisFree(ctx_);
}

void RedisMatchHandoffStore::put(const MatchHandoff& match) {
    std::lock_guard<std::mutex> lock(mutex_);

    const std::string key = handoff_key(match.room_code);
    const std::string value = std::to_string(match.white_account_id) + ":" + std::to_string(match.black_account_id);
    freeReplyObject(exec(ctx_, "SETEX %s %d %s", key.c_str(), constants::kMatchHandoffTtlSeconds, value.c_str()));
}

std::optional<MatchHandoff> RedisMatchHandoffStore::find(const std::string& room_code) const {
    std::lock_guard<std::mutex> lock(mutex_);

    redisReply* reply = exec(ctx_, "GET %s", handoff_key(room_code).c_str());
    if (reply->type != REDIS_REPLY_STRING) {
        freeReplyObject(reply);
        return std::nullopt;
    }

    const std::string value = reply->str;
    freeReplyObject(reply);

    const size_t colon = value.find(':');
    if (colon == std::string::npos) {
        return std::nullopt;
    }
    const int white_account_id = std::stoi(value.substr(0, colon));
    const int black_account_id = std::stoi(value.substr(colon + 1));
    return MatchHandoff{ room_code, white_account_id, black_account_id };
}

void RedisMatchHandoffStore::remove(const std::string& room_code) {
    std::lock_guard<std::mutex> lock(mutex_);
    freeReplyObject(exec(ctx_, "DEL %s", handoff_key(room_code).c_str()));
}
