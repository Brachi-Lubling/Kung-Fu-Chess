#pragma once

#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "auth/AccountStore.h"
#include "lobby/MatchmakingQueue.h"
#include "server/ConnectionRegistry.h"
#include "server/RoomRegistry.h"

class LobbyCoordinator {
public:
    using SendFn = std::function<void(ConnectionId, const std::string&)>;

    LobbyCoordinator(RoomRegistry& rooms, ConnectionRegistry& connections, AccountStore& accounts, SendFn send);

    bool try_handle(ConnectionId id, int account_id, const std::string& line);

    void tick(int milliseconds);

private:
    void handle_play(ConnectionId id, int account_id);
    void handle_watch(ConnectionId id, int account_id, const std::string& room_code);

    RoomRegistry& rooms_;
    ConnectionRegistry& connections_;
    AccountStore& accounts_;
    SendFn send_;

    mutable std::mutex mutex_;
    MatchmakingQueue matchmaking_;
    std::vector<int> waiting_account_ids_;
};
