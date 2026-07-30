#include "server/RedisShardChannel.h"

#include <optional>
#include <stdexcept>

#include <hiredis/hiredis.h>

#include "protocol/ShardEnvelope.h"

#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/socket.h>
#endif

namespace {

std::string cmd_channel(const std::string& instance_id) {
    return "kfc:shard:" + instance_id + ":cmd";
}

std::string reply_channel(const std::string& instance_id) {
    return "kfc:shard:" + instance_id + ":reply";
}

redisContext* connect(const std::string& host, int port) {
    redisContext* ctx = redisConnect(host.c_str(), port);
    if (ctx == nullptr || ctx->err) {
        const std::string message = ctx ? ctx->errstr : "failed to allocate redis context";
        if (ctx) {
            redisFree(ctx);
        }
        throw std::runtime_error("Failed to connect to Redis: " + message);
    }
    return ctx;
}

}

RedisShardChannel::RedisShardChannel(const std::string& host, int port, std::string instance_id)
    : instance_id_(std::move(instance_id)) {
    publish_ctx_ = connect(host, port);
    subscribe_ctx_ = connect(host, port);

    redisReply* reply =
        static_cast<redisReply*>(redisCommand(subscribe_ctx_, "SUBSCRIBE %s", cmd_channel(instance_id_).c_str()));
    if (reply == nullptr) {
        throw std::runtime_error("Failed to subscribe to Redis channel: " + std::string(subscribe_ctx_->errstr));
    }
    freeReplyObject(reply);
}

RedisShardChannel::~RedisShardChannel() {
    redisFree(publish_ctx_);
    redisFree(subscribe_ctx_);
}

void RedisShardChannel::publish_reply(ConnectionId connection_id, const std::string& line) {
    const std::string payload = ShardEnvelope(connection_id, line).to_line();
    redisReply* reply = static_cast<redisReply*>(
        redisCommand(publish_ctx_, "PUBLISH %s %s", reply_channel(instance_id_).c_str(), payload.c_str()));
    if (reply == nullptr) {
        throw std::runtime_error("Failed to publish to Redis channel: " + std::string(publish_ctx_->errstr));
    }
    freeReplyObject(reply);
}

void RedisShardChannel::run(const EnvelopeHandler& handler) {
    running_ = true;
    while (running_) {
        redisReply* reply = nullptr;
        const int rc = redisGetReply(subscribe_ctx_, reinterpret_cast<void**>(&reply));
        if (rc != REDIS_OK || reply == nullptr) {
            break;
        }

        if (reply->type == REDIS_REPLY_ARRAY && reply->elements == 3 && reply->element[2]->str != nullptr) {
            std::optional<ShardEnvelope> envelope = ShardEnvelope::from_line(reply->element[2]->str);
            if (envelope) {
                handler(envelope->connection_id(), envelope->line());
            }
        }
        freeReplyObject(reply);
    }
}

void RedisShardChannel::stop() {
    running_ = false;
    // Forcibly closes the subscribe socket's read side so a concurrent, blocked run()
    // wakes up immediately instead of waiting for the next published message.
#ifdef _WIN32
    ::shutdown(static_cast<SOCKET>(subscribe_ctx_->fd), SD_BOTH);
#else
    ::shutdown(subscribe_ctx_->fd, SHUT_RDWR);
#endif
}
