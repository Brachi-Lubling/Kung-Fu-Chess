#pragma once

#include <string>

// Every path into the assets folder, in one place. Paths are relative to the
// executable's folder, which the program makes its working directory on startup.
namespace asset_paths {

inline const std::string kBoardImage = "assets/images/board.png";

inline const std::string kPiecesDir = "assets/images/pieces";
inline const std::string kStatesDir = "states";
inline const std::string kSpritesDir = "sprites";
inline const std::string kSpriteExtension = ".png";

inline const std::string kAnimationConfigFile = "config.json";
inline const std::string kFramesPerSecKey = "\"frames_per_sec\"";

}
