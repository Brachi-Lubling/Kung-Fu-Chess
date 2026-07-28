#include "rating/GameRatingUpdater.h"

#include <optional>

#include "auth/AccountStore.h"
#include "rating/EloRating.h"
#include "server/GameRoom.h"

void GameRatingUpdater::apply(GameRoom& room, AccountStore& accounts) {
    std::optional<GameResult> result = room.take_finished_result();
    if (!result) {
        return;
    }

    const int winner_rating = accounts.rating(result->winner_account_id);
    const int loser_rating = accounts.rating(result->loser_account_id);
    const RatingDeltas deltas = EloRating::compute(winner_rating, loser_rating);

    accounts.apply_rating_delta(result->winner_account_id, deltas.winner_delta);
    accounts.apply_rating_delta(result->loser_account_id, deltas.loser_delta);
}
