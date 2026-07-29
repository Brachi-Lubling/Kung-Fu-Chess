#include "Constants.h"
#include "allocator/InMemoryInstanceDirectory.h"
#include "allocator/RedisInstanceDirectory.h"
#include "auth/PostgresAccountStore.h"
#include "auth/SqliteAccountStore.h"
#include "server/GameServer.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include <windows.h>

namespace {

std::atomic<bool> shutdown_requested{ false };

BOOL WINAPI console_ctrl_handler(DWORD) {
    shutdown_requested = true;
    return TRUE;
}

// DATABASE_URL selects the backend so ops can point at Postgres without a
// rebuild; any other value (or unset) keeps the local SQLite file default.
std::unique_ptr<AccountStore> make_account_store() {
    char* database_url = nullptr;
    size_t database_url_len = 0;
    _dupenv_s(&database_url, &database_url_len, "DATABASE_URL");
    const std::unique_ptr<char, decltype(&free)> owned_url(database_url, &free);

    if (owned_url != nullptr) {
        const std::string url = owned_url.get();
        if (url.rfind("postgresql://", 0) == 0 || url.rfind("postgres://", 0) == 0) {
            return std::make_unique<PostgresAccountStore>(url);
        }
    }
    return std::make_unique<SqliteAccountStore>(constants::kAccountsDbPath);
}

// REDIS_URL ("host:port") selects a real Redis-backed instance directory;
// any other value (or unset) keeps a single in-process directory, correct
// for today's one running instance.
std::unique_ptr<InstanceDirectory> make_instance_directory() {
    char* redis_url = nullptr;
    size_t redis_url_len = 0;
    _dupenv_s(&redis_url, &redis_url_len, "REDIS_URL");
    const std::unique_ptr<char, decltype(&free)> owned_url(redis_url, &free);

    if (owned_url != nullptr) {
        const std::string url = owned_url.get();
        const size_t colon = url.find(':');
        if (colon != std::string::npos) {
            const std::string host = url.substr(0, colon);
            const int port = std::stoi(url.substr(colon + 1));
            return std::make_unique<RedisInstanceDirectory>(host, port);
        }
    }
    return std::make_unique<InMemoryInstanceDirectory>();
}

int run() {
    auto accounts = make_account_store();
    auto instances = make_instance_directory();
    GameServer server(*accounts, *instances);
    server.start(constants::kServerPort);
    std::cout << "Listening on port " << server.port() << "...\n";

    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(constants::kShutdownPollMs));
    }

    std::cout << "Shutting down...\n";
    server.stop();
    return 0;
}

}

int main() {
    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);

    try {
        return run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal startup error: " << e.what() << "\n";
        return 1;
    }
}
