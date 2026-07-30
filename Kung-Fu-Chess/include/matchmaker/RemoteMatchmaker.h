#pragma once

#include <optional>
#include <string>

#include "matchmaker/Matchmaker.h"
#include "matchmaker/MatchmakingQueryReply.h"
#include "server/RedisRequestClient.h"

// A Matchmaker that answers all four methods over the network via a kfc_matchmaker
// service reachable through RedisRequestClient. Every existing caller of Matchmaker&
// needs zero changes -- same "swap the implementation, not the call sites" shape
// RemoteAccountStore already proved for AccountStore.
class RemoteMatchmaker : public Matchmaker {
public:
    RemoteMatchmaker(const std::string& host, int port, std::string client_id);
    ~RemoteMatchmaker() override = default;

    // No-op: kfc_matchmaker drives MatchmakingQueue's clock inside its own process: a
    // remote caller has nothing of its own to advance over the wire.
    void tick(int milliseconds) override;

    EnqueueOutcome enqueue(int account_id, int rating) override;

    std::optional<MatchedInstance> poll(int account_id) override;

    bool cancel(int account_id) override;

    std::optional<long long> waiting_ms(int account_id) const override;

private:
    MatchmakingQueryReply send(const std::string& line) const;

    // RedisRequestClient::request() does real socket I/O and advances an internal request
    // counter -- mutable so waiting_ms() can stay const at the Matchmaker interface level,
    // the same reason RemoteAccountStore keeps a mutable RedisRequestClient too.
    mutable RedisRequestClient client_;
};
