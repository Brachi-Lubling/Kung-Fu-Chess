#pragma once

#include "Img.h"

#include <string>
#include <unordered_map>

class ImageCache {
public:
    Img& get(const std::string& path);

    Img& get_resized(const std::string& path, int width, int height, bool keep_aspect = true);

private:
    std::unordered_map<std::string, Img> images_;
    std::unordered_map<std::string, Img> resized_images_;
};
