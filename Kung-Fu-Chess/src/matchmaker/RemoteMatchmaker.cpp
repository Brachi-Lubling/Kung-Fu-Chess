#include "matchmaker/RemoteMatchmaker.h"

#include <stdexcept>

#include "Constants.h"
#include "matchmaker/MatchmakingQuery.h"

namespace {

std::optional<MatchedInstance> outcome_from_reply(const MatchmakingQueryReply& reply) {
    switch (reply.kind()) {
        case MatchmakingQueryReply::Kind::waiting:
            return std::nullopt;
        case MatchmakingQueryReply::Kind::matched:
            return MatchedInstance{ *reply.room_code(), *reply.color(), reply.instance_id(), reply.host(),
                                     reply.port() };
        case MatchmakingQueryReply::Kind::capacity_exhausted:
            return MatchedInstance{ *reply.room_code(), *reply.color(), std::nullopt, std::nullopt, std::nullopt };
        case MatchmakingQueryReply::Kind::not_found:
        case MatchmakingQueryReply::Kind::cancelled:
        case MatchmakingQueryReply::Kind::elapsed:
            break;
    }
    throw std::runtime_error("Matchmaker service returned an unexpected reply kind for enqueue/poll");
}

}

RemoteMatchmaker::RemoteMatchmaker(const std::string& host, int port, std::string client_id)
    : client_(host, port, std::move(client_id)) {
}

void RemoteMatchmaker::tick(int) {
}

MatchmakingQueryReply RemoteMatchmaker::send(const std::string& line) const {
    std::optional<std::string> reply_line =
        client_.request(constants::kMatchmakingRequestQueue, line, constants::kMatchmakingRequestTimeoutSeconds);
    if (!reply_line) {
        throw std::runtime_error("Matchmaker service did not respond in time");
    }

    std::optional<MatchmakingQueryReply> reply = MatchmakingQueryReply::from_line(*reply_line);
    if (!reply) {
        throw std::runtime_error("Matchmaker service returned an unparseable reply: " + *reply_line);
    }
    return *reply;
}

EnqueueOutcome RemoteMatchmaker::enqueue(int account_id, int rating) {
    const MatchmakingQueryReply reply = send(MatchmakingQuery::enqueue(account_id, rating).to_line());
    return EnqueueOutcome{ outcome_from_reply(reply), reply.paired_account_id() };
}

std::optional<MatchedInstance> RemoteMatchmaker::poll(int account_id) {
    const MatchmakingQueryReply reply = send(MatchmakingQuery::poll(account_id).to_line());
    return outcome_from_reply(reply);
}

bool RemoteMatchmaker::cancel(int account_id) {
    const MatchmakingQueryReply reply = send(MatchmakingQuery::cancel(account_id).to_line());
    if (reply.kind() != MatchmakingQueryReply::Kind::cancelled) {
        throw std::runtime_error("Matchmaker service returned an unexpected reply kind for cancel");
    }
    return *reply.did_cancel();
}

std::optional<long long> RemoteMatchmaker::waiting_ms(int account_id) const {
    const MatchmakingQueryReply reply = send(MatchmakingQuery::waiting_ms(account_id).to_line());
    if (reply.kind() != MatchmakingQueryReply::Kind::elapsed) {
        throw std::runtime_error("Matchmaker service returned an unexpected reply kind for waiting_ms");
    }
    return reply.waiting_ms();
}
