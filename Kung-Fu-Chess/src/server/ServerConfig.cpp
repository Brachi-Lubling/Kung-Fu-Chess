#include "server/ServerConfig.h"

#include <stdexcept>

uint16_t ServerConfig::resolve_port(const std::optional<std::string>& raw, uint16_t default_port) {
    if (!raw || raw->empty()) {
        return default_port;
    }
    const int parsed = std::stoi(*raw);
    if (parsed < 1 || parsed > 65535) {
        throw std::runtime_error("Invalid port: " + *raw);
    }
    return static_cast<uint16_t>(parsed);
}

std::string ServerConfig::resolve_instance_id(const std::optional<std::string>& raw, const std::string& default_id) {
    if (!raw || raw->empty()) {
        return default_id;
    }
    return *raw;
}

std::string ServerConfig::resolve_host(const std::optional<std::string>& raw, const std::string& default_host) {
    if (!raw || raw->empty()) {
        return default_host;
    }
    return *raw;
}
