#pragma once

#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "Constants.h"
#include "auth/AccountStore.h"
#include "lobby/MatchmakingQueue.h"
#include "server/RoomRegistry.h"
#include "server/SessionStore.h"

class LobbyCoordinator {
public:
    using SendFn = std::function<void(ConnectionId, const std::string&)>;
    using RoomAllocator = std::function<GameRoom&(const std::string& room_code)>;

    LobbyCoordinator(RoomRegistry& rooms, SessionStore& sessions, AccountStore& accounts, SendFn send,
                      RoomAllocator allocator = nullptr,
                      int capacity_per_instance = constants::kCapacityPerInstance);

    bool try_handle(ConnectionId id, int account_id, const std::string& line);

    void tick(int milliseconds);

private:
    void handle_play(ConnectionId id, int account_id);
    void handle_watch(ConnectionId id, int account_id, const std::string& room_code);

    RoomRegistry& rooms_;
    SessionStore& sessions_;
    AccountStore& accounts_;
    SendFn send_;
    RoomAllocator allocator_;
    int capacity_per_instance_;

    mutable std::mutex mutex_;
    MatchmakingQueue matchmaking_;
    std::vector<int> waiting_account_ids_;
};
