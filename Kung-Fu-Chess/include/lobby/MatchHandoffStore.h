#pragma once

#include <optional>
#include <string>

struct MatchHandoff {
    std::string room_code;
    int white_account_id;
    int black_account_id;
};

class MatchHandoffStore {
public:
    MatchHandoffStore() = default;
    virtual ~MatchHandoffStore() = default;

    MatchHandoffStore(const MatchHandoffStore&) = delete;
    MatchHandoffStore& operator=(const MatchHandoffStore&) = delete;

    virtual void put(const MatchHandoff& match) = 0;

    virtual std::optional<MatchHandoff> find(const std::string& room_code) const = 0;

    virtual void remove(const std::string& room_code) = 0;
};
