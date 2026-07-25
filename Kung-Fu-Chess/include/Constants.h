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
    inline constexpr uint16_t kServerPort = 9002;
    inline constexpr int kStartingRating = 1200;
    inline constexpr int kMatchmakingTimeoutSeconds = 20;
    // Relative to the server's working directory; created on first run if absent.
    inline const std::string kAccountsDbPath = "accounts.db";

    inline constexpr int kServerTickMs = 16;
    // Number of background threads ticking/broadcasting rooms, each permanently owning
    // a fixed subset of rooms (see RoomRegistry). Tune up if room count grows; rooms
    // never move partitions once created (no room GC), so no rebalancing exists.
    inline constexpr int kTickThreadCount = 4;
    inline constexpr int kPasswordSaltBytes = 16;
    inline constexpr int kRoomCodeLength = 6;
    inline constexpr int kShutdownPollMs = 100;
}
