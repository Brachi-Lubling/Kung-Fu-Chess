#include "server/RedisRequestClient.h"

#include <stdexcept>

#include <hiredis/hiredis.h>

#include "protocol/RequestEnvelope.h"

namespace {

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

std::string reply_key_for(const std::string& queue_key, const std::string& request_id) {
    return queue_key + ":reply:" + request_id;
}

}

RedisRequestClient::RedisRequestClient(const std::string& host, int port, std::string client_id)
    : client_id_(std::move(client_id)) {
    ctx_ = connect(host, port);
}

RedisRequestClient::~RedisRequestClient() {
    redisFree(ctx_);
}

std::optional<std::string> RedisRequestClient::request(const std::string& queue_key, const std::string& payload,
                                                         int timeout_seconds) {
    const std::string request_id = client_id_ + ":" + std::to_string(next_request_id_++);
    const std::string line = RequestEnvelope(request_id, payload).to_line();

    redisReply* push_reply =
        static_cast<redisReply*>(redisCommand(ctx_, "LPUSH %s %s", queue_key.c_str(), line.c_str()));
    if (push_reply == nullptr) {
        throw std::runtime_error("Failed to push RPC request: " + std::string(ctx_->errstr));
    }
    freeReplyObject(push_reply);

    const std::string reply_key = reply_key_for(queue_key, request_id);
    redisReply* reply =
        static_cast<redisReply*>(redisCommand(ctx_, "BRPOP %s %d", reply_key.c_str(), timeout_seconds));
    if (reply == nullptr) {
        throw std::runtime_error("Failed to wait for RPC reply: " + std::string(ctx_->errstr));
    }

    std::optional<std::string> result;
    if (reply->type == REDIS_REPLY_ARRAY && reply->elements == 2 && reply->element[1]->str != nullptr) {
        result = std::string(reply->element[1]->str);
    }
    freeReplyObject(reply);
    return result;
}
