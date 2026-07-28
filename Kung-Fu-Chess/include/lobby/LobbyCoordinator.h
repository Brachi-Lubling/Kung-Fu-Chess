#pragma once

#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#pragma warning(push, 0)
#include <websocketpp/common/connection_hdl.hpp>
#pragma warning(pop)

#include "auth/AccountStore.h"
#include "lobby/MatchmakingQueue.h"
#include "server/ConnectionRegistry.h"
#include "server/RoomRegistry.h"

class LobbyCoordinator {
public:
    using SendFn = std::function<void(websocketpp::connection_hdl, const std::string&)>;

    LobbyCoordinator(RoomRegistry& rooms, ConnectionRegistry& connections, AccountStore& accounts, SendFn send);

    bool try_handle(websocketpp::connection_hdl hdl, int account_id, const std::string& line);

    void tick(int milliseconds);

private:
    void handle_play(websocketpp::connection_hdl hdl, int account_id);
    void handle_watch(websocketpp::connection_hdl hdl, int account_id, const std::string& room_code);

    RoomRegistry& rooms_;
    ConnectionRegistry& connections_;
    AccountStore& accounts_;
    SendFn send_;

    mutable std::mutex mutex_;
    MatchmakingQueue matchmaking_;
    std::vector<int> waiting_account_ids_;
};
