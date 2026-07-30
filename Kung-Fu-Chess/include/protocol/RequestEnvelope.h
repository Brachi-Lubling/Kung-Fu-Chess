#pragma once

#include <optional>
#include <string>

// Wraps a single RPC request's opaque payload with the request_id used to correlate it with
// its reply, so one shared request queue can carry many different callers' payloads at once.
// Mirrors ShardEnvelope's shape exactly -- splits on the first space only, so the payload
// itself may contain further spaces.
class RequestEnvelope {
public:
    RequestEnvelope(std::string request_id, std::string payload);

    std::string to_line() const;

    static std::optional<RequestEnvelope> from_line(const std::string& line);

    const std::string& request_id() const { return request_id_; }
    const std::string& payload() const { return payload_; }

    bool operator==(const RequestEnvelope& other) const;

private:
    std::string request_id_;
    std::string payload_;
};
