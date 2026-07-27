#include "ImageCache.h"

namespace {

std::string resized_image_key(const std::string& path, int width, int height, bool keep_aspect) {
    return path + '@' + std::to_string(width) + 'x' + std::to_string(height) + (keep_aspect ? 'k' : 's');
}

}

Img& ImageCache::get(const std::string& path) {
    auto it = images_.find(path);
    if (it != images_.end()) {
        return it->second;
    }

    Img loaded;
    loaded.read(path);
    return images_.emplace(path, std::move(loaded)).first->second;
}

Img& ImageCache::get_resized(const std::string& path, int width, int height, bool keep_aspect) {
    const std::string key = resized_image_key(path, width, height, keep_aspect);
    auto it = resized_images_.find(key);
    if (it != resized_images_.end()) {
        return it->second;
    }

    Img resized;
    resized.read(path, { width, height }, keep_aspect);
    return resized_images_.emplace(key, std::move(resized)).first->second;
}
