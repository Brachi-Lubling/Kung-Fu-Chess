#include "ThirdParty/doctest.h"

#include <optional>

#include "Constants.h"
#include "GameEngine.h"
#include "GameRoom.h"
#include "Parser.h"
#include "Position.h"

namespace {

Board make_board() {
    return Parser::parse_board({
        "bR bN .",
        ".  .  .",
        "wR .  wN",
    });
}

std::optional<PieceSnapshot> find_piece(const GameSnapshot& snap, Color color, PieceType type) {
    for (const PieceSnapshot& piece : snap.pieces) {
        if (piece.color == color && piece.type == type) {
            return piece;
        }
    }
    return std::nullopt;
}

} // namespace

TEST_SUITE("GameRoom") {

TEST_CASE("a freshly constructed room's snapshot reflects the board it was constructed with") {
    GameRoom room(make_board());

    GameSnapshot snap = room.snapshot();

    CHECK(snap.board_width == 3);
    CHECK(snap.pieces.size() == 4);
}

TEST_CASE("a well-formed click line selects the piece at that cell") {
    GameRoom room(make_board());

    room.apply_command("click 0 2", Color::w); // (0,2) = wR

    CHECK(room.snapshot().selected_w == Position{ 0, 2 });
}

TEST_CASE("an unknown command line is silently ignored, leaving the selection unchanged") {
    GameRoom room(make_board());

    room.apply_command("foo 1 2", Color::w);

    CHECK(room.snapshot().selected_w == std::nullopt);
}

TEST_CASE("a spectator (std::nullopt acting color) command is silently ignored, leaving the selection unchanged") {
    GameRoom room(make_board());

    room.apply_command("click 0 2", std::nullopt); // (0,2) = wR

    CHECK(room.snapshot().selected_w == std::nullopt);
}

TEST_CASE("tick advances the clock like Controller::wait, arriving after the full travel time") {
    GameRoom room(make_board());
    room.apply_command("click 0 2", Color::w); // select wR at (0,2)
    room.apply_command("click 0 1", Color::w); // move up to (0,1); 1 cell of travel time

    room.tick(static_cast<int>(GameEngine::kDefaultMoveMsPerCell));

    std::optional<PieceSnapshot> wr = find_piece(room.snapshot(), Color::w, PieceType::R);
    REQUIRE(wr.has_value());
    CHECK(wr->pixels_location.x == 0);
    CHECK(wr->pixels_location.y == constants::kCellSizePx);
}

TEST_CASE("two independently constructed rooms never interfere with each other's selection") {
    GameRoom room_a(make_board());
    GameRoom room_b(make_board());

    room_a.apply_command("click 0 2", Color::w); // select wR at (0,2) in room_a only

    CHECK(room_a.snapshot().selected_w == Position{ 0, 2 });
    CHECK(room_b.snapshot().selected_w == std::nullopt);
}

}

TEST_SUITE("GameRoom::claim_seat") {

TEST_CASE("the first claim on a fresh room is white") {
    GameRoom room(make_board());

    CHECK(room.claim_seat() == Color::w);
}

TEST_CASE("the second claim on a room is black") {
    GameRoom room(make_board());

    CHECK(room.claim_seat() == Color::w);
    CHECK(room.claim_seat() == Color::b);
}

TEST_CASE("the third claim on a room, with both seats taken, is a spectator") {
    GameRoom room(make_board());
    room.claim_seat();
    room.claim_seat();

    CHECK(room.claim_seat() == std::nullopt);
}

TEST_CASE("further claims after both seats are taken stay spectator") {
    GameRoom room(make_board());
    room.claim_seat();
    room.claim_seat();
    room.claim_seat();

    CHECK(room.claim_seat() == std::nullopt);
}

TEST_CASE("two independently constructed rooms have independent seat state") {
    GameRoom room_a(make_board());
    GameRoom room_b(make_board());

    room_a.claim_seat(); // consumes white in room_a only

    CHECK(room_b.claim_seat() == Color::w);
}

}
