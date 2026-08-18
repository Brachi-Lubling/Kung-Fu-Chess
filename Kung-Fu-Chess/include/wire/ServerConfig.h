#pragma once

#include <cstdint>
#include <optional>
#include <string>

class ServerConfig {
public:
    static uint16_t resolve_port(const std::optional<std::string>& raw, uint16_t default_port);

    static std::string resolve_instance_id(const std::optional<std::string>& raw, const std::string& default_id);

    static std::string resolve_host(const std::optional<std::string>& raw, const std::string& default_host);
};
