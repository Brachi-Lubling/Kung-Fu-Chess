#pragma once

#include "engine/GameSnapshot.h"
#include "GraphicsComponent.h"
#include "board/Types.h"

#include <string>
#include <unordered_map>

class PieceAnimator {
public:
    const std::string& frame_path(const PieceSnapshot& piece, int dt_ms);

private:
    GraphicsComponent& component_for(const PieceSnapshot& piece);

    std::unordered_map<int, GraphicsComponent> components_;
};
