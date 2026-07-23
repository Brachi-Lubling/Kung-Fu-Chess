#pragma once

#include <optional>
#include <string>

class RoomIdUtils {
public:
    // Strips one leading '/' if present and any trailing "?query"; returns
    // nullopt if what remains is empty (root path / empty resource).
    static std::optional<std::string> from_resource(const std::string& resource);
};
