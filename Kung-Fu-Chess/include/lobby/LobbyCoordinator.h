#pragma once

#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "Constants.h"
#include "allocator/InstanceDirectory.h"
#include "auth/AccountStore.h"
#include "lobby/MatchHandoffStore.h"
#include "lobby/MatchmakingQueue.h"
#include "server/RoomRegistry.h"
#include "server/SessionStore.h"

class LobbyCoordinator {
public:
    using SendFn = std::function<void(ConnectionId, const std::string&)>;
    using RoomAllocator = std::function<GameRoom&(const std::string& room_code)>;

    LobbyCoordinator(RoomRegistry& rooms, SessionStore& sessions, AccountStore& accounts,
                      InstanceDirectory& instances, MatchHandoffStore& handoffs, SendFn send,
                      RoomAllocator allocator = nullptr,
                      int capacity_per_instance = constants::kCapacityPerInstance,
                      std::string instance_id = "local", std::string host = constants::kServerHost,
                      uint16_t port = constants::kServerPort);

    bool try_handle(ConnectionId id, int account_id, const std::string& line);

    void tick(int milliseconds);

private:
    void handle_play(ConnectionId id, int account_id);
    void handle_watch(ConnectionId id, int account_id, const std::string& room_code);
    void handle_resume(ConnectionId id, int account_id, const std::string& room_code);

    void report_heartbeat();

    RoomRegistry& rooms_;
    SessionStore& sessions_;
    AccountStore& accounts_;
    InstanceDirectory& instances_;
    MatchHandoffStore& handoffs_;
    SendFn send_;
    RoomAllocator allocator_;
    int capacity_per_instance_;
    std::string instance_id_;
    std::string host_;
    uint16_t port_;

    mutable std::mutex mutex_;
    MatchmakingQueue matchmaking_;
    std::vector<int> waiting_account_ids_;
    long long ms_since_heartbeat_ = 0;
};
