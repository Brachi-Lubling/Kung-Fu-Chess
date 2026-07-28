#pragma once

#include <string>

// Every word the player reads, in one place.
namespace ui_text {

inline const std::string kWindowTitle = "Kung Fu Chess";

inline const std::string kLoginButton = "Login";
inline const std::string kRegisterButton = "Register";
inline const std::string kPlayButton = "Play";
inline const std::string kWatchButton = "Watch";
inline const std::string kJoinButton = "Join";
inline const std::string kBackButton = "Back";

inline const std::string kSearching = "Searching for an opponent...";
inline const std::string kGameOver = "Game Over";
inline const std::string kDisconnected = "Not connected to server";

inline const std::string kWhite = "White";
inline const std::string kBlack = "Black";
inline const std::string kSpectator = "Spectator";

inline const std::string kGreetingPrefix = "Hi ";
inline const std::string kRoomLabel = "Room: ";
inline const std::string kSeatLabel = "    You are: ";
inline const std::string kRatingLabel = "    Rating: ";
inline const std::string kScoreLabel = "Score: ";

inline const std::string kHistoryTypeColumn = "Type";
inline const std::string kHistoryFromColumn = "From";
inline const std::string kHistoryToColumn = "To";

inline const std::string kBadCredentials = "Invalid username or password.";
inline const std::string kUsernameTaken = "Username already taken.";
inline const std::string kAlreadyLoggedIn = "Already logged in.";
inline const std::string kSignInFailed = "Could not sign you in.";

inline const std::string kRoomNotFound = "No room with that code.";
inline const std::string kWatchFailed = "Could not join that room.";

inline const std::string kStoppedPrefix = "Kung Fu Chess stopped: ";
inline const std::string kUnknownError = "unknown error";

}
