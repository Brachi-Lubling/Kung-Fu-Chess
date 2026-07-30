#pragma once

#include <atomic>
#include <functional>
#include <string>

#include "server/ConnectionId.h"

struct redisContext;

// The Shard side of the Gateway<->Shard Redis pub/sub transport. Subscribes to this
// instance's command channel (kfc:shard:{instance_id}:cmd) and publishes onto its reply
// channel (kfc:shard:{instance_id}:reply) -- both carry ShardEnvelope-encoded lines, the
// only envelope shape on either channel.
class RedisShardChannel {
public:
    using EnvelopeHandler = std::function<void(ConnectionId connection_id, const std::string& line)>;

    RedisShardChannel(const std::string& host, int port, std::string instance_id);
    ~RedisShardChannel();

    RedisShardChannel(const RedisShardChannel&) = delete;
    RedisShardChannel& operator=(const RedisShardChannel&) = delete;

    void publish_reply(ConnectionId connection_id, const std::string& line);

    // Blocks the calling thread, invoking `handler` for every envelope received on this
    // instance's command channel, until stop() is called from another thread.
    void run(const EnvelopeHandler& handler);

    // Forcibly unblocks a concurrent run() by shutting down its socket, rather than
    // relying on a poll timeout -- keeps the idle case a true blocking wait instead of a
    // periodic busy-check.
    void stop();

private:
    redisContext* publish_ctx_;
    redisContext* subscribe_ctx_;
    std::string instance_id_;
    std::atomic<bool> running_{ false };
};
