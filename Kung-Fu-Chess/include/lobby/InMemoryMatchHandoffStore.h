#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include "lobby/MatchHandoffStore.h"

class InMemoryMatchHandoffStore : public MatchHandoffStore {
public:
    void put(const MatchHandoff& match) override;

    std::optional<MatchHandoff> find(const std::string& room_code) const override;

    void remove(const std::string& room_code) override;

private:
    std::unordered_map<std::string, MatchHandoff> matches_;
    mutable std::mutex mutex_;
};
