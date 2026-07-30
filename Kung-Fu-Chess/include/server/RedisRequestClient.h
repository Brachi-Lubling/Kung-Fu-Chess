#pragma once

#include <atomic>
#include <cstdint>
#include <optional>
#include <string>

struct redisContext;

// Blocking request/reply RPC over a Redis work queue: LPUSH a request onto `queue_key`,
// BRPOP the dedicated reply key derived from it. Unlike RedisPubSubChannel (fire-and-forget
// pub/sub -- a message published while nobody is subscribed is lost), this is the right
// primitive for a synchronous call like "log this account in": at-least-one-worker delivery
// via a shared list, and a reply that waits for exactly the request that produced it.
// Domain-agnostic -- carries an opaque string payload, so callers own their own wire format
// on top (e.g. a future AccountStore RPC client encoding AuthCommand/AuthReply lines).
class RedisRequestClient {
public:
    // `client_id` need only be unique per requesting process (e.g. an instance_id already
    // in use elsewhere) -- combined with a local counter, it makes every request_id this
    // client ever sends globally unique with no random-number generation needed.
    RedisRequestClient(const std::string& host, int port, std::string client_id);
    ~RedisRequestClient();

    RedisRequestClient(const RedisRequestClient&) = delete;
    RedisRequestClient& operator=(const RedisRequestClient&) = delete;

    // Sends `payload` on `queue_key` and blocks up to `timeout_seconds` for a reply.
    // Returns nullopt if no worker replies in time.
    std::optional<std::string> request(const std::string& queue_key, const std::string& payload,
                                        int timeout_seconds);

private:
    redisContext* ctx_;
    std::string client_id_;
    std::atomic<uint64_t> next_request_id_{ 0 };
};
