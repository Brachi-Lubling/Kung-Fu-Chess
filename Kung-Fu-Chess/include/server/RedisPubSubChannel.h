#pragma once

#include <atomic>
#include <functional>
#include <string>

#include "server/ConnectionId.h"

struct redisContext;

// A bidirectional Redis pub/sub pair: subscribes to one channel and publishes
// ShardEnvelope-encoded lines onto another. A Shard subscribes to its own command
// channel and publishes onto its own reply channel; the Gateway does the exact inverse
// for each live Shard instance it talks to -- same class, swapped channel names (see
// ShardChannelNames.h for the shared naming convention).
class RedisPubSubChannel {
public:
    using EnvelopeHandler = std::function<void(ConnectionId connection_id, const std::string& line)>;

    RedisPubSubChannel(const std::string& host, int port, std::string subscribe_channel,
                        std::string publish_channel);
    ~RedisPubSubChannel();

    RedisPubSubChannel(const RedisPubSubChannel&) = delete;
    RedisPubSubChannel& operator=(const RedisPubSubChannel&) = delete;

    void publish(ConnectionId connection_id, const std::string& line);

    // Blocks the calling thread, invoking `handler` for every envelope received on the
    // subscribe channel, until stop() is called from another thread.
    void run(const EnvelopeHandler& handler);

    // Forcibly unblocks a concurrent run() by shutting down its socket, rather than
    // relying on a poll timeout -- keeps the idle case a true blocking wait instead of a
    // periodic busy-check.
    void stop();

private:
    redisContext* publish_ctx_;
    redisContext* subscribe_ctx_;
    std::string publish_channel_;
    std::atomic<bool> running_{ false };
};
