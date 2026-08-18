#pragma once

#include <atomic>
#include <functional>
#include <string>

struct redisContext;

// The serving side of RedisRequestClient's work queue: BRPOPs `queue_key` in a blocking
// loop, calls `handler` with each request's payload, and LPUSHes the handler's return value
// onto that request's own reply key with a bounded TTL, so an abandoned request's reply key
// doesn't linger forever. Multiple RedisRequestServer processes can BRPOP the same
// queue_key concurrently -- Redis hands each pushed request to exactly one popper, which is
// what would let a future second kfc_auth replica share the load for free.
class RedisRequestServer {
public:
    using RequestHandler = std::function<std::string(const std::string& payload)>;

    RedisRequestServer(const std::string& host, int port, std::string queue_key, int reply_ttl_seconds);
    ~RedisRequestServer();

    RedisRequestServer(const RedisRequestServer&) = delete;
    RedisRequestServer& operator=(const RedisRequestServer&) = delete;

    // Blocks the calling thread, invoking `handler` for every request popped from the
    // queue, until stop() is called from another thread.
    void run(const RequestHandler& handler);

    // Forcibly unblocks a concurrent run() by shutting down its socket, rather than
    // relying on a poll timeout -- same technique as RedisPubSubChannel::stop().
    void stop();

private:
    redisContext* pop_ctx_;
    redisContext* push_ctx_;
    std::string queue_key_;
    int reply_ttl_seconds_;
    std::atomic<bool> running_{ false };
};
