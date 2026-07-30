#include "matchmaker/MatchmakingRequestDispatcher.h"

#include <optional>

#include "matchmaker/Matchmaker.h"
#include "matchmaker/MatchmakingQuery.h"
#include "matchmaker/MatchmakingQueryReply.h"

namespace {

// Shared by both `enqueue` (which polls immediately after enqueuing, folding the two
// calls LobbyCoordinator::handle_play makes today into one wire round trip) and `poll`
// itself. `paired_account_id` is only ever non-nullopt for the `enqueue` case -- it's the
// other account this call itself just paired with (see MatchmakingQueryReply::matched's
// own doc comment for why the calling Shard needs this).
std::string encode_poll_outcome(const std::optional<MatchedInstance>& outcome,
                                 std::optional<int> paired_account_id = std::nullopt) {
    if (!outcome) {
        return MatchmakingQueryReply::waiting().to_line();
    }
    if (!outcome->instance_id) {
        return MatchmakingQueryReply::capacity_exhausted(outcome->room_code, outcome->color, paired_account_id)
            .to_line();
    }
    return MatchmakingQueryReply::matched(outcome->room_code, outcome->color, *outcome->instance_id, *outcome->host,
                                          *outcome->port, paired_account_id)
        .to_line();
}

}

std::string MatchmakingRequestDispatcher::dispatch(Matchmaker& matchmaker, const std::string& payload) {
    std::optional<MatchmakingQuery> query = MatchmakingQuery::from_line(payload);
    if (!query) {
        // Defensive only -- this protocol is never exposed to a game client, only to
        // RemoteMatchmaker's own generated lines, so a malformed payload here would mean
        // a version mismatch, not untrusted input.
        return MatchmakingQueryReply::not_found().to_line();
    }

    switch (query->kind()) {
        case MatchmakingQuery::Kind::enqueue: {
            std::optional<int> paired_account_id = matchmaker.enqueue(query->account_id(), *query->rating());
            return encode_poll_outcome(matchmaker.poll(query->account_id()), paired_account_id);
        }
        case MatchmakingQuery::Kind::poll:
            return encode_poll_outcome(matchmaker.poll(query->account_id()));
        case MatchmakingQuery::Kind::cancel:
            return MatchmakingQueryReply::cancelled(matchmaker.cancel(query->account_id())).to_line();
        case MatchmakingQuery::Kind::waiting_ms:
            break;
    }
    return MatchmakingQueryReply::elapsed(matchmaker.waiting_ms(query->account_id())).to_line();
}
