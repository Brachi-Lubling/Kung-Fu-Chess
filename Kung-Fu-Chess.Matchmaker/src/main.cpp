// Linux/CMake only -- this executable is never built by the MSVC/.sln workflow.
#include "Constants.h"
#include "allocator/RedisInstanceDirectory.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "matchmaker/MatchmakingRequestDispatcher.h"
#include "server/RedisRequestServer.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

namespace {

std::atomic<bool> shutdown_requested{ false };

void signal_handler(int) {
    shutdown_requested = true;
}

std::optional<std::string> read_env(const char* name) {
    const char* value = std::getenv(name);
    if (value == nullptr) {
        return std::nullopt;
    }
    return std::string(value);
}

std::pair<std::string, int> require_redis_url() {
    const std::optional<std::string> redis_url = read_env("REDIS_URL");
    if (!redis_url) {
        throw std::runtime_error("REDIS_URL is required -- kfc_matchmaker only talks to Shards over Redis");
    }
    const size_t colon = redis_url->find(':');
    if (colon == std::string::npos) {
        throw std::runtime_error("REDIS_URL must be host:port, got: " + *redis_url);
    }
    return { redis_url->substr(0, colon), std::stoi(redis_url->substr(colon + 1)) };
}

int run() {
    const auto [redis_host, redis_port] = require_redis_url();

    RedisInstanceDirectory instances(redis_host, redis_port);
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);

    RedisRequestServer server(redis_host, redis_port, constants::kMatchmakingRequestQueue,
                               constants::kRpcReplyTtlSeconds);

    std::thread worker_thread([&server, &matchmaker] {
        server.run([&matchmaker](const std::string& payload) {
            return MatchmakingRequestDispatcher::dispatch(matchmaker, payload);
        });
    });

    std::cout << "kfc_matchmaker listening via Redis (" << redis_host << ":" << redis_port << ")...\n";

    // Doubles as the shutdown-poll loop and the matchmaking clock's driver -- timeout
    // precision only needs to be within a few hundred ms, so kShutdownPollMs is a fine
    // tick granularity, and it avoids a second thread just for this.
    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(constants::kShutdownPollMs));
        matchmaker.tick(constants::kShutdownPollMs);
    }

    std::cout << "Shutting down...\n";
    server.stop();
    if (worker_thread.joinable()) {
        worker_thread.join();
    }
    return 0;
}

}

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    try {
        return run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal startup error: " << e.what() << "\n";
        return 1;
    }
}
