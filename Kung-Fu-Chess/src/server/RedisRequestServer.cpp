#include "server/RedisRequestServer.h"

#include <optional>
#include <stdexcept>

#include <hiredis/hiredis.h>

#include "protocol/RequestEnvelope.h"

#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/socket.h>
#endif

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

}

RedisRequestServer::RedisRequestServer(const std::string& host, int port, std::string queue_key,
                                        int reply_ttl_seconds)
    : queue_key_(std::move(queue_key)), reply_ttl_seconds_(reply_ttl_seconds) {
    pop_ctx_ = connect(host, port);
    push_ctx_ = connect(host, port);
}

RedisRequestServer::~RedisRequestServer() {
    redisFree(pop_ctx_);
    redisFree(push_ctx_);
}

void RedisRequestServer::run(const RequestHandler& handler) {
    running_ = true;
    while (running_) {
        redisReply* reply = static_cast<redisReply*>(redisCommand(pop_ctx_, "BRPOP %s 0", queue_key_.c_str()));
        if (reply == nullptr) {
            break;
        }

        if (reply->type == REDIS_REPLY_ARRAY && reply->elements == 2 && reply->element[1]->str != nullptr) {
            std::optional<RequestEnvelope> envelope = RequestEnvelope::from_line(reply->element[1]->str);
            if (envelope) {
                const std::string result = handler(envelope->payload());
                const std::string reply_key = queue_key_ + ":reply:" + envelope->request_id();

                redisReply* push_reply = static_cast<redisReply*>(
                    redisCommand(push_ctx_, "LPUSH %s %s", reply_key.c_str(), result.c_str()));
                if (push_reply != nullptr) {
                    freeReplyObject(push_reply);
                }
                redisReply* expire_reply = static_cast<redisReply*>(
                    redisCommand(push_ctx_, "EXPIRE %s %d", reply_key.c_str(), reply_ttl_seconds_));
                if (expire_reply != nullptr) {
                    freeReplyObject(expire_reply);
                }
            }
        }
        freeReplyObject(reply);
    }
}

void RedisRequestServer::stop() {
    running_ = false;
#ifdef _WIN32
    ::shutdown(static_cast<SOCKET>(pop_ctx_->fd), SD_BOTH);
#else
    ::shutdown(pop_ctx_->fd, SHUT_RDWR);
#endif
}
