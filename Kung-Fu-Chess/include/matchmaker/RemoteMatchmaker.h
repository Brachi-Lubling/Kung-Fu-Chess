#pragma once

#include <optional>
#include <string>

#include "matchmaker/Matchmaker.h"
#include "matchmaker/MatchmakingQueryReply.h"
#include "wire/RedisRequestClient.h"

class RemoteMatchmaker : public Matchmaker {
public:
    RemoteMatchmaker(const std::string& host, int port, std::string client_id);
    ~RemoteMatchmaker() override = default;

    void tick(int milliseconds) override;

    EnqueueOutcome enqueue(int account_id, int rating) override;

    std::optional<MatchedInstance> poll(int account_id) override;

    bool cancel(int account_id) override;

    std::optional<long long> waiting_ms(int account_id) const override;

private:
    MatchmakingQueryReply send(const std::string& line) const;

    mutable RedisRequestClient client_;
};
