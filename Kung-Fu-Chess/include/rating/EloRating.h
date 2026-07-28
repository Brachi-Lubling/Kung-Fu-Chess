#pragma once

struct RatingDeltas {
    int winner_delta;
    int loser_delta;
};

class EloRating {
public:
    static RatingDeltas compute(int winner_rating, int loser_rating);
};
