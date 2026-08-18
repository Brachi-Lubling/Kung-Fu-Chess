#pragma once

#include <cstdint>
#include <string>

namespace constants {
    inline constexpr int kCellSizePx = 100;
    inline constexpr int kBoardWidth = 8;
    inline constexpr int kBoardHeight = 8;
    inline constexpr long long kCooldownMs = 1000;
    inline constexpr long long kDefaultMoveMsPerCell = 1000;
    inline constexpr long long kJumpDurationMs = 1000;
    inline const std::string kServerHost = "localhost";
    inline constexpr uint16_t kServerPort = 9002;
    inline constexpr int kStartingRating = 1200;
    inline constexpr int kEloKFactor = 32;
    inline constexpr int kMatchmakingTimeoutSeconds = 20;
    inline constexpr int kMatchmakingRatingBand = 200;
    inline constexpr int kReconnectGracePeriodSeconds = 20;
    inline const std::string kAccountsDbPath = "accounts.db";

    inline constexpr int kServerTickMs = 16;
    inline constexpr int kTickThreadCount = 4;
    inline constexpr int kPasswordSaltBytes = 16;
    inline constexpr int kRoomCodeLength = 6;
    inline constexpr int kShutdownPollMs = 100;
    inline constexpr int kCapacityPerInstance = 20;
    inline constexpr int kInstanceHeartbeatIntervalMs = 3000;
    inline constexpr int kMatchHandoffTtlSeconds = kMatchmakingTimeoutSeconds;
    inline const std::string kDisconnectSentinel = "__gateway_disconnect__";

    inline constexpr int kRpcReplyTtlSeconds = 30;

    inline const std::string kAuthRequestQueue = "kfc:auth:requests";
    inline constexpr int kAuthRequestTimeoutSeconds = 5;

    inline const std::string kMatchmakingRequestQueue = "kfc:matchmaker:requests";
    inline constexpr int kMatchmakingRequestTimeoutSeconds = 5;
}
