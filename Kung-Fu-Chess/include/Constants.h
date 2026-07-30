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
    // A redirected client is expected to resume within one matchmaking timeout; past
    // that the handoff is presumed abandoned so a real Redis backend can expire it.
    inline constexpr int kMatchHandoffTtlSeconds = kMatchmakingTimeoutSeconds;
    // Reserved token a Gateway sends on a Shard's command channel in place of a real
    // wire line to signal a client socket closed. Never collides with real
    // AuthCommand/LobbyCommand/Command syntax, all of which start with a plain token.
    inline const std::string kDisconnectSentinel = "__gateway_disconnect__";

    // How long a RedisRequestServer leaves an unclaimed reply key alive -- generous
    // headroom over any single request/reply timeout a caller might use, so a slow-to-poll
    // caller still finds its reply, without leaking keys forever if a caller crashes
    // mid-request.
    inline constexpr int kRpcReplyTtlSeconds = 30;

    // The one shared work queue every Shard's RemoteAccountStore pushes onto and every
    // kfc_auth replica BRPOPs from.
    inline const std::string kAuthRequestQueue = "kfc:auth:requests";
    // How long a Shard's RemoteAccountStore waits for kfc_auth to reply before treating the
    // call as failed -- long enough to tolerate a brief kfc_auth restart, short enough that
    // a player logging in notices a real failure rather than an indefinite hang.
    inline constexpr int kAuthRequestTimeoutSeconds = 5;

    // The one shared work queue every Shard's RemoteMatchmaker pushes onto and kfc_matchmaker
    // BRPOPs from -- mirrors kAuthRequestQueue's role exactly.
    inline const std::string kMatchmakingRequestQueue = "kfc:matchmaker:requests";
    // Same reasoning as kAuthRequestTimeoutSeconds -- a matchmaking call is on a player's
    // "play" click, same latency budget as a login.
    inline constexpr int kMatchmakingRequestTimeoutSeconds = 5;
}
