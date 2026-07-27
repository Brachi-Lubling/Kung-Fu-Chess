#include "PieceAnimator.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <unordered_map>

#include "AssetPaths.h"

namespace {

const std::unordered_map<PieceType, char> kPieceTypeLetters{
    { PieceType::K, 'K' }, { PieceType::Q, 'Q' }, { PieceType::R, 'R' },
    { PieceType::B, 'B' }, { PieceType::N, 'N' }, { PieceType::P, 'P' },
};

const std::unordered_map<PieceState, std::string> kStateFolders{
    { PieceState::idle, "idle" },
    { PieceState::move, "move" },
    { PieceState::jump, "jump" },
    { PieceState::short_rest, "short_rest" },
    { PieceState::long_rest, "long_rest" },
};

char color_letter(Color color) {
    return color == Color::w ? 'W' : 'B';
}

std::string state_dir(PieceType type, Color color, PieceState state) {
    std::string piece_folder = std::string(1, kPieceTypeLetters.at(type)) + color_letter(color);
    return asset_paths::kPiecesDir + "/" + piece_folder + "/" + asset_paths::kStatesDir + "/" +
           kStateFolders.at(state);
}

std::vector<std::string> frame_paths_in(const std::string& dir) {
    std::vector<std::string> paths;
    for (int n = 1;; ++n) {
        std::string path =
            dir + "/" + asset_paths::kSpritesDir + "/" + std::to_string(n) + asset_paths::kSpriteExtension;
        if (!std::filesystem::exists(path)) {
            break;
        }
        paths.push_back(path);
    }
    return paths;
}

int frames_per_sec_in(const std::string& dir) {
    const std::string config_path = dir + "/" + asset_paths::kAnimationConfigFile;
    std::ifstream config_file(config_path);
    std::string text((std::istreambuf_iterator<char>(config_file)), std::istreambuf_iterator<char>());

    std::size_t key = text.find(asset_paths::kFramesPerSecKey);
    if (key == std::string::npos) {
        throw std::runtime_error("missing frames_per_sec in " + config_path);
    }
    std::size_t colon = text.find(':', key);
    return std::stoi(text.substr(colon + 1));
}

int state_key(PieceType type, Color color, PieceState state) {
    return (static_cast<int>(type) * 2 + static_cast<int>(color)) * 8 + static_cast<int>(state);
}

}

GraphicsComponent& PieceAnimator::component_for(const PieceSnapshot& piece) {
    int key = state_key(piece.type, piece.color, piece.state);
    auto it = components_.find(key);
    if (it != components_.end()) {
        return it->second;
    }

    std::string dir = state_dir(piece.type, piece.color, piece.state);
    int frame_duration_ms = 1000 / frames_per_sec_in(dir);
    return components_.emplace(key, GraphicsComponent(frame_paths_in(dir), frame_duration_ms)).first->second;
}

void PieceAnimator::advance(int dt_ms) {
    elapsed_ms_ += dt_ms;
}

const std::string& PieceAnimator::frame_path(const PieceSnapshot& piece) {
    return component_for(piece).frame_path_at(elapsed_ms_);
}

std::vector<std::string> PieceAnimator::all_frame_paths() {
    std::vector<std::string> paths;
    for (const auto& [type, letter] : kPieceTypeLetters) {
        for (Color color : { Color::w, Color::b }) {
            for (const auto& [state, folder] : kStateFolders) {
                PieceSnapshot piece{};
                piece.type = type;
                piece.color = color;
                piece.state = state;

                const std::vector<std::string>& frames = component_for(piece).frame_paths();
                paths.insert(paths.end(), frames.begin(), frames.end());
            }
        }
    }
    return paths;
}
