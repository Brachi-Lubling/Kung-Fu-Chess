#include "lobby/InMemoryMatchHandoffStore.h"

void InMemoryMatchHandoffStore::put(const MatchHandoff& match) {
    std::lock_guard<std::mutex> lock(mutex_);
    matches_[match.room_code] = match;
}

std::optional<MatchHandoff> InMemoryMatchHandoffStore::find(const std::string& room_code) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = matches_.find(room_code);
    if (it == matches_.end()) {
        return std::nullopt;
    }
    return it->second;
}

void InMemoryMatchHandoffStore::remove(const std::string& room_code) {
    std::lock_guard<std::mutex> lock(mutex_);
    matches_.erase(room_code);
}
