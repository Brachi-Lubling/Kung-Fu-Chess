#pragma once

#include "engine/GameSnapshot.h"
#include "GraphicsComponent.h"
#include "board/Types.h"

#include <string>
#include <unordered_map>
#include <vector>

class PieceAnimator {
public:
    void advance(int dt_ms);

    const std::string& frame_path(const PieceSnapshot& piece);

    std::vector<std::string> all_frame_paths();

private:
    GraphicsComponent& component_for(const PieceSnapshot& piece);

    std::unordered_map<int, GraphicsComponent> components_;
    long long elapsed_ms_ = 0;
};
