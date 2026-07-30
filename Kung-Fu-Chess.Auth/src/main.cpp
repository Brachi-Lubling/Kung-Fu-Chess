// Linux/CMake only -- this executable is never built by the MSVC/.sln workflow.
#include "Constants.h"
#include "auth/AccountRequestDispatcher.h"
#include "auth/AccountStore.h"
#include "auth/PostgresAccountStore.h"
#include "auth/SqliteAccountStore.h"
#include "server/RedisRequestServer.h"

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

// Same DATABASE_URL convention as Kung-Fu-Chess.Server/src/main.cpp used before this
// service existed -- kfc_auth is now the one place that still owns a real AccountStore
// backend; every Shard talks to it over Redis via RemoteAccountStore instead.
std::unique_ptr<AccountStore> make_account_store() {
    const std::optional<std::string> database_url = read_env("DATABASE_URL");
    if (database_url) {
        if (database_url->rfind("postgresql://", 0) == 0 || database_url->rfind("postgres://", 0) == 0) {
            return std::make_unique<PostgresAccountStore>(*database_url);
        }
    }
    return std::make_unique<SqliteAccountStore>(constants::kAccountsDbPath);
}

std::pair<std::string, int> require_redis_url() {
    const std::optional<std::string> redis_url = read_env("REDIS_URL");
    if (!redis_url) {
        throw std::runtime_error("REDIS_URL is required -- kfc_auth only talks to Shards over Redis");
    }
    const size_t colon = redis_url->find(':');
    if (colon == std::string::npos) {
        throw std::runtime_error("REDIS_URL must be host:port, got: " + *redis_url);
    }
    return { redis_url->substr(0, colon), std::stoi(redis_url->substr(colon + 1)) };
}

int run() {
    std::unique_ptr<AccountStore> accounts = make_account_store();
    const auto [redis_host, redis_port] = require_redis_url();

    RedisRequestServer server(redis_host, redis_port, constants::kAuthRequestQueue, constants::kRpcReplyTtlSeconds);

    std::thread worker_thread([&server, &accounts] {
        server.run([&accounts](const std::string& payload) {
            return AccountRequestDispatcher::dispatch(*accounts, payload);
        });
    });

    std::cout << "kfc_auth listening via Redis (" << redis_host << ":" << redis_port << ")...\n";

    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(constants::kShutdownPollMs));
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
