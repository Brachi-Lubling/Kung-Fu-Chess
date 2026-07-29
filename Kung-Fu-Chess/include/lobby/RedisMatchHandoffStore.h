#pragma once

#include <mutex>
#include <optional>
#include <string>

#include "lobby/MatchHandoffStore.h"

struct redisContext;

class RedisMatchHandoffStore : public MatchHandoffStore {
public:
    RedisMatchHandoffStore(const std::string& host, int port);
    ~RedisMatchHandoffStore() override;

    void put(const MatchHandoff& match) override;

    std::optional<MatchHandoff> find(const std::string& room_code) const override;

    void remove(const std::string& room_code) override;

private:
    redisContext* ctx_;
    mutable std::mutex mutex_;
};
