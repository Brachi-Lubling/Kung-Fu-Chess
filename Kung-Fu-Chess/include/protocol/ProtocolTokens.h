#pragma once

#include <string>

// Every word that travels on the wire, in one place. Only the to_line/from_line of the
// protocol layer may mention these; everything above it works in enums and types.
namespace protocol_tokens {

// Client -> server, in-game
inline const std::string kClick = "click";
inline const std::string kJump = "jump";
inline const std::string kDeselect = "deselect";

// Client -> server, auth
inline const std::string kLogin = "login";
inline const std::string kRegister = "register";

// Client -> server, lobby
inline const std::string kPlay = "play";
inline const std::string kWatch = "watch";
inline const std::string kResume = "resume";

// Server -> client, auth
inline const std::string kAuthOk = "auth_ok";
inline const std::string kAuthFail = "auth_fail";
inline const std::string kBadCredentials = "bad_credentials";
inline const std::string kUsernameTaken = "username_taken";
inline const std::string kAlreadyLoggedIn = "already_logged_in";

// Server -> client, lobby
inline const std::string kLobbySearching = "lobby_searching";
inline const std::string kLobbyMatched = "lobby_matched";
inline const std::string kLobbyWatchJoined = "lobby_watch_joined";
inline const std::string kLobbyWatchFail = "lobby_watch_fail";
inline const std::string kLobbyPlayFail = "lobby_play_fail";
inline const std::string kLobbyRedirect = "lobby_redirect";
inline const std::string kLobbyTimeout = "lobby_timeout";
inline const std::string kRoomNotFound = "room_not_found";
inline const std::string kServerBusy = "server_busy";

// Any reason or failure a peer sent that this build does not recognise.
inline const std::string kUnknown = "unknown";

// Shard -> Auth service (internal RPC over RedisRequestClient/RedisRequestServer, never
// seen by a game client)
inline const std::string kAccountRating = "account_rating";
inline const std::string kAccountApplyRatingDelta = "account_apply_rating_delta";

// Auth service -> Shard
inline const std::string kAccountQueryOk = "account_query_ok";
inline const std::string kAccountQueryNotFound = "account_query_not_found";
inline const std::string kAccountQueryError = "account_query_error";

// Shard -> Matchmaker service (internal RPC, never seen by a game client)
inline const std::string kMatchmakingEnqueue = "mm_enqueue";
inline const std::string kMatchmakingPoll = "mm_poll";
inline const std::string kMatchmakingCancel = "mm_cancel";
inline const std::string kMatchmakingWaitingMs = "mm_waiting_ms";

// Matchmaker service -> Shard
inline const std::string kMatchmakingMatched = "mm_matched";
inline const std::string kMatchmakingWaiting = "mm_waiting";
inline const std::string kMatchmakingNotFound = "mm_not_found";
inline const std::string kMatchmakingCancelled = "mm_cancelled";
inline const std::string kMatchmakingElapsed = "mm_elapsed";
inline const std::string kMatchmakingCapacityExhausted = "mm_capacity_exhausted";

// Seat occupancy payload
inline const std::string kSeatTaken = "1";
inline const std::string kSeatFree = "0";

}
