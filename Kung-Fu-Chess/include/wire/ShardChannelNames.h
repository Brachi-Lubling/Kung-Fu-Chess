#pragma once

#include <string>

// The two Redis pub/sub channel names a Shard instance uses to talk to its Gateway.
// Shared so the Shard (subscribes to cmd, publishes to reply) and the Gateway
// (publishes to cmd, subscribes to reply) always agree on the exact naming.
namespace shard_channel_names {

inline std::string cmd(const std::string& instance_id) {
    return "kfc:shard:" + instance_id + ":cmd";
}

inline std::string reply(const std::string& instance_id) {
    return "kfc:shard:" + instance_id + ":reply";
}

}
