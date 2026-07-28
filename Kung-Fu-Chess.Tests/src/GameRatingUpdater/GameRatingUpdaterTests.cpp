#include "ThirdParty/doctest.h"

#include "rating/GameRatingUpdater.h"

#include "auth/SqliteAccountStore.h"
#include "Constants.h"
#include "engine/GameEngine.h"
#include "rating/EloRating.h"
#include "server/GameRoom.h"
#include "protocol/Parser.h"

namespace {

Board make_board() {
    return Parser::parse_board({
        "wR . bK",
        ".  wK .",
    });
}

}

TEST_SUITE("GameRatingUpdater::apply") {

TEST_CASE("a finished king-capture game updates both accounts' ratings by the Elo deltas for their prior ratings") {
    SqliteAccountStore accounts(":memory:");
    const int winner_id = *accounts.create_account("winner", "pw");
    const int loser_id = *accounts.create_account("loser", "pw");
    const RatingDeltas expected = EloRating::compute(accounts.rating(winner_id), accounts.rating(loser_id));

    GameRoom room(make_board());
    room.add_member(1, Color::w, winner_id);
    room.add_member(2, Color::b, loser_id);
    room.apply_command(1, "click 0 0");
    room.apply_command(1, "click 2 0");
    room.tick(static_cast<int>(GameEngine::kDefaultMoveMsPerCell) * 2);
    REQUIRE(room.snapshot().is_game_over);

    GameRatingUpdater::apply(room, accounts);

    CHECK(accounts.rating(winner_id) == constants::kStartingRating + expected.winner_delta);
    CHECK(accounts.rating(loser_id) == constants::kStartingRating + expected.loser_delta);
}

TEST_CASE("calling apply again on the same room afterward is a no-op, ratings unchanged") {
    SqliteAccountStore accounts(":memory:");
    const int winner_id = *accounts.create_account("winner", "pw");
    const int loser_id = *accounts.create_account("loser", "pw");

    GameRoom room(make_board());
    room.add_member(1, Color::w, winner_id);
    room.add_member(2, Color::b, loser_id);
    room.apply_command(1, "click 0 0");
    room.apply_command(1, "click 2 0");
    room.tick(static_cast<int>(GameEngine::kDefaultMoveMsPerCell) * 2);
    REQUIRE(room.snapshot().is_game_over);

    GameRatingUpdater::apply(room, accounts);
    const int winner_rating_after_first_apply = accounts.rating(winner_id);
    const int loser_rating_after_first_apply = accounts.rating(loser_id);

    GameRatingUpdater::apply(room, accounts);

    CHECK(accounts.rating(winner_id) == winner_rating_after_first_apply);
    CHECK(accounts.rating(loser_id) == loser_rating_after_first_apply);
}

TEST_CASE("a room that hasn't finished leaves both ratings untouched") {
    SqliteAccountStore accounts(":memory:");
    const int white_id = *accounts.create_account("white", "pw");
    const int black_id = *accounts.create_account("black", "pw");

    GameRoom room(make_board());
    room.add_member(1, Color::w, white_id);
    room.add_member(2, Color::b, black_id);

    GameRatingUpdater::apply(room, accounts);

    CHECK(accounts.rating(white_id) == constants::kStartingRating);
    CHECK(accounts.rating(black_id) == constants::kStartingRating);
}

}
