#include "RoomIdUtils.h"

std::optional<std::string> RoomIdUtils::from_resource(const std::string& resource) {
    std::string id = resource;

    if (!id.empty() && id.front() == '/') {
        id.erase(0, 1);
    }

    const std::size_t query_pos = id.find('?');
    if (query_pos != std::string::npos) {
        id.erase(query_pos);
    }

    if (id.empty()) {
        return std::nullopt;
    }

    return id;
}
