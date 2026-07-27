#pragma once

#include <string>
#include <vector>

class GraphicsComponent {
public:
    GraphicsComponent(std::vector<std::string> frame_paths, int frame_duration_ms);

    const std::string& frame_path_at(long long elapsed_ms) const;

    const std::vector<std::string>& frame_paths() const { return frame_paths_; }

private:
    std::vector<std::string> frame_paths_;
    int frame_duration_ms_;
};
