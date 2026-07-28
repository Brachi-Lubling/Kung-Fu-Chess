#include "ThirdParty/doctest.h"

#include "rating/EloRating.h"

TEST_SUITE("EloRating::compute") {

TEST_CASE("equal ratings split the K-factor evenly, winner gains what loser loses") {
    RatingDeltas deltas = EloRating::compute(1200, 1200);

    CHECK(deltas.winner_delta == 16);
    CHECK(deltas.loser_delta == -16);
}

TEST_CASE("an underdog winning against a much higher-rated opponent gains close to the full K-factor") {
    RatingDeltas deltas = EloRating::compute(1200, 1800);

    CHECK(deltas.winner_delta == 31);
    CHECK(deltas.loser_delta == -31);
}

TEST_CASE("a heavy favorite winning against a much lower-rated opponent gains almost nothing") {
    RatingDeltas deltas = EloRating::compute(1800, 1200);

    CHECK(deltas.winner_delta == 1);
    CHECK(deltas.loser_delta == -1);
}

TEST_CASE("a slight favorite winning a close match gains a moderate amount") {
    RatingDeltas deltas = EloRating::compute(1250, 1200);

    CHECK(deltas.winner_delta == 14);
    CHECK(deltas.loser_delta == -14);
}

TEST_CASE("an extreme mismatch rounds both deltas down to zero instead of going negative") {
    RatingDeltas deltas = EloRating::compute(2000, 1200);

    CHECK(deltas.winner_delta == 0);
    CHECK(deltas.loser_delta == 0);
}

}
