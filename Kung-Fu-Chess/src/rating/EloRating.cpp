#include "rating/EloRating.h"

#include <cmath>

#include "Constants.h"

RatingDeltas EloRating::compute(int winner_rating, int loser_rating) {
    double expected_winner = 1.0 / (1.0 + std::pow(10.0, (loser_rating - winner_rating) / 400.0));
    int winner_delta = static_cast<int>(std::lround(constants::kEloKFactor * (1.0 - expected_winner)));
    return RatingDeltas{ winner_delta, -winner_delta };
}
