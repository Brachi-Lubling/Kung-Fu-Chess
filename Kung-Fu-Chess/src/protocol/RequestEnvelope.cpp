#include "protocol/RequestEnvelope.h"

RequestEnvelope::RequestEnvelope(std::string request_id, std::string payload)
    : request_id_(std::move(request_id)), payload_(std::move(payload)) {
}

std::string RequestEnvelope::to_line() const {
    return request_id_ + " " + payload_;
}

std::optional<RequestEnvelope> RequestEnvelope::from_line(const std::string& line) {
    const size_t space = line.find(' ');
    if (space == std::string::npos) {
        return std::nullopt;
    }

    std::string request_id = line.substr(0, space);
    if (request_id.empty()) {
        return std::nullopt;
    }

    return RequestEnvelope(std::move(request_id), line.substr(space + 1));
}

bool RequestEnvelope::operator==(const RequestEnvelope& other) const {
    return request_id_ == other.request_id_ && payload_ == other.payload_;
}
