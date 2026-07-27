#include "GraphicsComponent.h"

#include <stdexcept>

GraphicsComponent::GraphicsComponent(std::vector<std::string> frame_paths, int frame_duration_ms)
    : frame_paths_(std::move(frame_paths)), frame_duration_ms_(frame_duration_ms) {
    if (frame_paths_.empty() || frame_duration_ms_ <= 0) {
        throw std::invalid_argument("GraphicsComponent needs at least one frame and a positive frame duration.");
    }
}

const std::string& GraphicsComponent::frame_path_at(long long elapsed_ms) const {
    const long long frame = (elapsed_ms / frame_duration_ms_) % static_cast<long long>(frame_paths_.size());
    return frame_paths_[static_cast<std::size_t>(frame)];
}
