#include "protocol/ShardEnvelope.h"

#include <charconv>

ShardEnvelope::ShardEnvelope(ConnectionId connection_id, std::string line)
    : connection_id_(connection_id), line_(std::move(line)) {
}

std::string ShardEnvelope::to_line() const {
    return std::to_string(connection_id_) + " " + line_;
}

std::optional<ShardEnvelope> ShardEnvelope::from_line(const std::string& line) {
    const size_t space = line.find(' ');
    if (space == std::string::npos) {
        return std::nullopt;
    }

    ConnectionId connection_id = 0;
    const char* begin = line.data();
    const char* end = line.data() + space;
    const auto [ptr, ec] = std::from_chars(begin, end, connection_id);
    if (ec != std::errc() || ptr != end) {
        return std::nullopt;
    }

    return ShardEnvelope(connection_id, line.substr(space + 1));
}

bool ShardEnvelope::operator==(const ShardEnvelope& other) const {
    return connection_id_ == other.connection_id_ && line_ == other.line_;
}
