#pragma once

#include <functional>
#include <mutex>
#include <optional>
#include <string>

#pragma warning(push, 0)
#include <websocketpp/common/connection_hdl.hpp>
#pragma warning(pop)

#include "lobby/MatchmakingQueue.h"
#include "server/ConnectionRegistry.h"
#include "server/RoomRegistry.h"

class LobbyCoordinator {
public:
    using SendFn = std::function<void(websocketpp::connection_hdl, const std::string&)>;

    LobbyCoordinator(RoomRegistry& rooms, ConnectionRegistry& connections, SendFn send);

    bool try_handle(websocketpp::connection_hdl hdl, int account_id, const std::string& line);

    void tick(int milliseconds);

private:
    void handle_play(websocketpp::connection_hdl hdl, int account_id);
    void handle_watch(websocketpp::connection_hdl hdl, int account_id, const std::string& room_code);

    RoomRegistry& rooms_;
    ConnectionRegistry& connections_;
    SendFn send_;

    mutable std::mutex mutex_;
    MatchmakingQueue matchmaking_;
    std::optional<int> waiting_account_id_;
};
