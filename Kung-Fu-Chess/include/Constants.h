#pragma once

#include <cstdint>

namespace constants {
    inline constexpr int kCellSizePx = 100;
    inline constexpr int kBoardWidth = 8;
    inline constexpr int kBoardHeight = 8;
    inline constexpr long long kCooldownMs = 1000;
    inline constexpr long long kDefaultMoveMsPerCell = 1000;
    inline constexpr long long kJumpDurationMs = 1000;
    inline constexpr uint16_t kServerPort = 9002;
}
