#include "Constants.h"
#include "auth/SqliteAccountStore.h"
#include "server/GameServer.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

#include <windows.h>

namespace {

std::atomic<bool> shutdown_requested{ false };

BOOL WINAPI console_ctrl_handler(DWORD) {
    shutdown_requested = true;
    return TRUE;
}

}

int main() {
    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);

    SqliteAccountStore accounts(constants::kAccountsDbPath);
    GameServer server(accounts);
    server.start(constants::kServerPort);
    std::cout << "Listening on port " << server.port() << "...\n";

    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(constants::kShutdownPollMs));
    }

    std::cout << "Shutting down...\n";
    server.stop();
    return 0;
}
