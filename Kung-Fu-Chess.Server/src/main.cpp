#include "Constants.h"
#include "allocator/InMemoryInstanceDirectory.h"
#include "allocator/RedisInstanceDirectory.h"
#include "auth/PostgresAccountStore.h"
#include "auth/RemoteAccountStore.h"
#include "auth/SqliteAccountStore.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "lobby/RedisMatchHandoffStore.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "matchmaker/RemoteMatchmaker.h"
#include "server/GameServer.h"
#include "server/RedisPubSubChannel.h"
#include "server/ServerConfig.h"
#include "server/ShardChannelNames.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

std::atomic<bool> shutdown_requested{ false };

#ifdef _WIN32

BOOL WINAPI console_ctrl_handler(DWORD) {
    shutdown_requested = true;
    return TRUE;
}

void install_shutdown_handler() {
    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);
}

std::optional<std::string> read_env(const char* name) {
    char* value = nullptr;
    size_t value_len = 0;
    _dupenv_s(&value, &value_len, name);
    const std::unique_ptr<char, decltype(&free)> owned(value, &free);
    if (owned == nullptr) {
        return std::nullopt;
    }
    return std::string(owned.get());
}

#else

void signal_handler(int) {
    shutdown_requested = true;
}

void install_shutdown_handler() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);
}

std::optional<std::string> read_env(const char* name) {
    const char* value = std::getenv(name);
    if (value == nullptr) {
        return std::nullopt;
    }
    return std::string(value);
}

#endif

// AUTH_SERVICE (any non-empty value) routes account calls through kfc_auth over the same
// Redis connection every other Shard-wide seam already uses -- DATABASE_URL is then
// ignored, since kfc_auth is the one process left that still owns a real DB connection.
// Otherwise DATABASE_URL selects a local backend so ops can point at Postgres without a
// rebuild; any other value (or unset) keeps the local SQLite file default.
std::unique_ptr<AccountStore> make_account_store(const std::string& redis_host, int redis_port,
                                                  const std::string& instance_id) {
    if (read_env("AUTH_SERVICE")) {
        return std::make_unique<RemoteAccountStore>(redis_host, redis_port, instance_id);
    }

    const std::optional<std::string> database_url = read_env("DATABASE_URL");
    if (database_url) {
        if (database_url->rfind("postgresql://", 0) == 0 || database_url->rfind("postgres://", 0) == 0) {
            return std::make_unique<PostgresAccountStore>(*database_url);
        }
    }
    return std::make_unique<SqliteAccountStore>(constants::kAccountsDbPath);
}

// REDIS_URL ("host:port") selects a real Redis-backed instance directory;
// any other value (or unset) keeps a single in-process directory, correct
// for today's one running instance.
std::unique_ptr<InstanceDirectory> make_instance_directory() {
    const std::optional<std::string> redis_url = read_env("REDIS_URL");
    if (redis_url) {
        const size_t colon = redis_url->find(':');
        if (colon != std::string::npos) {
            const std::string host = redis_url->substr(0, colon);
            const int port = std::stoi(redis_url->substr(colon + 1));
            return std::make_unique<RedisInstanceDirectory>(host, port);
        }
    }
    return std::make_unique<InMemoryInstanceDirectory>();
}

// Same REDIS_URL as the instance directory -- one Redis serves both, per the
// project's "one technology instead of two" preference. Without it, handoffs stay
// in-process, correct as long as only one instance is actually running.
std::unique_ptr<MatchHandoffStore> make_match_handoff_store() {
    const std::optional<std::string> redis_url = read_env("REDIS_URL");
    if (redis_url) {
        const size_t colon = redis_url->find(':');
        if (colon != std::string::npos) {
            const std::string host = redis_url->substr(0, colon);
            const int port = std::stoi(redis_url->substr(colon + 1));
            return std::make_unique<RedisMatchHandoffStore>(host, port);
        }
    }
    return std::make_unique<InMemoryMatchHandoffStore>();
}

// MATCHMAKER_SERVICE (any non-empty value) routes matchmaking calls through kfc_matchmaker
// over the same Redis connection every other Shard-wide seam already uses -- mirrors
// AUTH_SERVICE/RemoteAccountStore exactly. Otherwise keeps a local InMemoryMatchmaker,
// correct as long as only one instance is actually running.
std::unique_ptr<Matchmaker> make_matchmaker(const std::string& redis_host, int redis_port,
                                             const std::string& instance_id, InstanceDirectory& instances) {
    if (read_env("MATCHMAKER_SERVICE")) {
        return std::make_unique<RemoteMatchmaker>(redis_host, redis_port, instance_id);
    }
    return std::make_unique<InMemoryMatchmaker>(instances, constants::kCapacityPerInstance);
}

// A Shard never listens for clients directly -- it only ever talks to a Gateway, over
// the same REDIS_URL already used for InstanceDirectory/MatchHandoffStore. Required,
// not optional: without it there is no way for this process to receive anything.
std::pair<std::string, int> require_redis_url() {
    const std::optional<std::string> redis_url = read_env("REDIS_URL");
    if (!redis_url) {
        throw std::runtime_error("REDIS_URL is required -- a Shard only talks to a Gateway, never to clients directly");
    }
    const size_t colon = redis_url->find(':');
    if (colon == std::string::npos) {
        throw std::runtime_error("REDIS_URL must be host:port, got: " + *redis_url);
    }
    return { redis_url->substr(0, colon), std::stoi(redis_url->substr(colon + 1)) };
}

int run() {
    const auto [redis_host, redis_port] = require_redis_url();
    const std::string instance_id = ServerConfig::resolve_instance_id(read_env("KFC_INSTANCE_ID"), "local");

    auto accounts = make_account_store(redis_host, redis_port, instance_id);
    auto instances = make_instance_directory();
    auto handoffs = make_match_handoff_store();
    auto matchmaker = make_matchmaker(redis_host, redis_port, instance_id, *instances);
    const std::string host = ServerConfig::resolve_host(read_env("KFC_HOST"), constants::kServerHost);
    const uint16_t port = ServerConfig::resolve_port(read_env("KFC_PORT"), constants::kServerPort);

    RedisPubSubChannel channel(redis_host, redis_port, shard_channel_names::cmd(instance_id),
                                shard_channel_names::reply(instance_id));

    GameServer server(
        *accounts, *instances, *handoffs, *matchmaker, &Parser::standard_starting_board, GameEngine::kDefaultMoveMsPerCell,
        [](const std::string&, GameRoom& room, int milliseconds) { room.tick(milliseconds); },
        [&channel](const std::string&, const GameRoom& room, const std::string& payload) {
            for (const Member& member : room.members()) {
                channel.publish(member.id, payload);
            }
        },
        instance_id, host, port, [&channel](ConnectionId id, const std::string& line) { channel.publish(id, line); });

    server.start_ticking();
    std::thread redis_thread([&channel, &server] {
        channel.run([&server](ConnectionId id, const std::string& line) { server.handle_line(id, line); });
    });

    std::cout << "Listening as instance '" << instance_id << "' via Redis (" << redis_host << ":" << redis_port
              << ")...\n";

    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(constants::kShutdownPollMs));
    }

    std::cout << "Shutting down...\n";
    channel.stop();
    if (redis_thread.joinable()) {
        redis_thread.join();
    }
    server.stop();
    return 0;
}

}

int main() {
    install_shutdown_handler();

    try {
        return run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal startup error: " << e.what() << "\n";
        return 1;
    }
}
