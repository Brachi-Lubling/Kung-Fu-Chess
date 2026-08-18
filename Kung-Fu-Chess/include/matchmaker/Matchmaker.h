#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "board/Types.h"

struct MatchedInstance {
    std::string room_code;
    Color color;
    std::optional<std::string> instance_id;
    std::optional<std::string> host;
    std::optional<uint16_t> port;
};

struct EnqueueOutcome {
    std::optional<MatchedInstance> own_outcome;
    std::optional<int> paired_account_id;
};

class Matchmaker {
public:
    Matchmaker() = default;
    virtual ~Matchmaker() = default;

    Matchmaker(const Matchmaker&) = delete;
    Matchmaker& operator=(const Matchmaker&) = delete;

    virtual void tick(int milliseconds) = 0;
    virtual EnqueueOutcome enqueue(int account_id, int rating) = 0;
    virtual std::optional<MatchedInstance> poll(int account_id) = 0;
    virtual bool cancel(int account_id) = 0;
    virtual std::optional<long long> waiting_ms(int account_id) const = 0;
};
