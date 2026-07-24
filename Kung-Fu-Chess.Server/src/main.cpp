#include "Constants.h"
#include "server/GameServer.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

#include <windows.h>

namespace {

// Set by the console control handler, polled by main()'s loop. The handler must
// not touch GameServer itself (stop() isn't safe to call concurrently with
// itself), so it only flips this flag; main() calls stop() once, synchronously.
std::atomic<bool> shutdown_requested{ false };

BOOL WINAPI console_ctrl_handler(DWORD /*ctrl_type*/) {
    shutdown_requested = true;
    return TRUE;
}

} // namespace

int main() {
    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);

    GameServer server(constants::kAccountsDbPath);
    server.start(constants::kServerPort);
    std::cout << "Listening on port " << server.port() << "...\n";

    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(constants::kShutdownPollMs));
    }

    std::cout << "Shutting down...\n";
    server.stop();
    return 0;
}
