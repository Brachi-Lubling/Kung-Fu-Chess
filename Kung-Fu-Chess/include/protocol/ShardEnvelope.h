#pragma once

#include <optional>
#include <string>

#include "server/ConnectionId.h"

// Wraps a wire-protocol line with the ConnectionId it belongs to, so a Gateway and a
// Shard can exchange Command/LobbyCommand/AuthCommand/LobbyReply/AuthReply lines over one
// shared Redis channel instead of a per-connection socket. This is the only envelope
// shape on that channel -- commands, replies, and the disconnect sentinel all use it.
class ShardEnvelope {
public:
    ShardEnvelope(ConnectionId connection_id, std::string line);

    std::string to_line() const;

    // Splits on the first space only -- everything after it is the untouched inner
    // payload line, which may itself contain further spaces (e.g. "click 3 4").
    static std::optional<ShardEnvelope> from_line(const std::string& line);

    ConnectionId connection_id() const { return connection_id_; }
    const std::string& line() const { return line_; }

    bool operator==(const ShardEnvelope& other) const;

private:
    ConnectionId connection_id_;
    std::string line_;
};
