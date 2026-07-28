#include "ThirdParty/doctest.h"

#include <optional>

#include "Constants.h"
#include "engine/GameEngine.h"
#include "server/GameRoom.h"
#include "protocol/Parser.h"
#include "board/Position.h"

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

std::optional<Member> find_member(const std::vector<Member>& members, ConnectionId id) {
    for (const Member& member : members) {
        if (member.id == id) {
            return member;
        }
    }
    return std::nullopt;
}

}

TEST_SUITE("GameRoom") {

TEST_CASE("a freshly constructed room's snapshot reflects the board it was constructed with") {
    GameRoom room(make_board());

    GameSnapshot snap = room.snapshot();

    CHECK(snap.board_width == 3);
    CHECK(snap.pieces.size() == 4);
}

TEST_CASE("a well-formed click line selects the piece at that cell") {
    GameRoom room(make_board());

    room.apply_command("click 0 2", Color::w);

    CHECK(room.snapshot().selected_w == Position{ 0, 2 });
}

TEST_CASE("an unknown command line is silently ignored, leaving the selection unchanged") {
    GameRoom room(make_board());

    room.apply_command("foo 1 2", Color::w);

    CHECK(room.snapshot().selected_w == std::nullopt);
}

TEST_CASE("a spectator (std::nullopt acting color) command is silently ignored, leaving the selection unchanged") {
    GameRoom room(make_board());

    room.apply_command("click 0 2", std::nullopt);

    CHECK(room.snapshot().selected_w == std::nullopt);
}

TEST_CASE("tick advances the clock like Controller::wait, arriving after the full travel time") {
    GameRoom room(make_board());
    room.apply_command("click 0 2", Color::w);
    room.apply_command("click 0 1", Color::w);

    room.tick(static_cast<int>(GameEngine::kDefaultMoveMsPerCell));

    std::optional<PieceSnapshot> wr = find_piece(room.snapshot(), Color::w, PieceType::R);
    REQUIRE(wr.has_value());
    CHECK(wr->pixels_location.x == 0);
    CHECK(wr->pixels_location.y == constants::kCellSizePx);
}

TEST_CASE("two independently constructed rooms never interfere with each other's selection") {
    GameRoom room_a(make_board());
    GameRoom room_b(make_board());

    room_a.apply_command("click 0 2", Color::w);

    CHECK(room_a.snapshot().selected_w == Position{ 0, 2 });
    CHECK(room_b.snapshot().selected_w == std::nullopt);
}

}

TEST_SUITE("GameRoom::members") {

TEST_CASE("a freshly constructed room has no members") {
    GameRoom room(make_board());

    CHECK(room.members().empty());
}

TEST_CASE("adding a member with a color makes it appear in members()") {
    GameRoom room(make_board());

    room.add_member(1, Color::w, 42);

    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 1);
    CHECK(members[0].id == 1);
    CHECK(members[0].color == Color::w);
    CHECK(members[0].account_id == 42);
}

TEST_CASE("adding a spectator (std::nullopt color) makes it appear in members() with no color") {
    GameRoom room(make_board());

    room.add_member(2, std::nullopt, 7);

    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 1);
    CHECK(members[0].color == std::nullopt);
    CHECK(members[0].account_id == 7);
}

TEST_CASE("adding two distinct members makes both appear in members()") {
    GameRoom room(make_board());

    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 2);

    std::optional<Member> white = find_member(members, 1);
    REQUIRE(white.has_value());
    CHECK(white->color == Color::w);
    CHECK(white->account_id == 10);

    std::optional<Member> black = find_member(members, 2);
    REQUIRE(black.has_value());
    CHECK(black->color == Color::b);
    CHECK(black->account_id == 20);
}

TEST_CASE("adding a member with an id already in use overwrites it in place, not a duplicate") {
    GameRoom room(make_board());

    room.add_member(1, Color::w, 10);
    room.add_member(1, std::nullopt, 99);

    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 1);
    CHECK(members[0].color == std::nullopt);
    CHECK(members[0].account_id == 99);
}

TEST_CASE("removing a member makes it disappear from members()") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);

    room.remove_member(1);

    CHECK(room.members().empty());
}

TEST_CASE("removing an id that was never a member is a no-op") {
    GameRoom room(make_board());

    room.remove_member(999);

    CHECK(room.members().empty());
}

TEST_CASE("two independently constructed rooms never interfere with each other's membership") {
    GameRoom room_a(make_board());
    GameRoom room_b(make_board());

    room_a.add_member(1, Color::w, 10);

    CHECK(room_b.members().empty());
}

}

TEST_SUITE("GameRoom::apply_command(ConnectionId)") {

TEST_CASE("a well-formed click line selects the piece at that cell on behalf of the member's color") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);

    room.apply_command(1, "click 0 2");

    CHECK(room.snapshot().selected_w == Position{ 0, 2 });
}

TEST_CASE("a spectator member's command is silently ignored, leaving the selection unchanged") {
    GameRoom room(make_board());
    room.add_member(2, std::nullopt, 10);

    room.apply_command(2, "click 0 2");

    CHECK(room.snapshot().selected_w == std::nullopt);
}

TEST_CASE("an id that was never a member is silently dropped, same as a spectator") {
    GameRoom room(make_board());

    room.apply_command(999, "click 0 2");

    CHECK(room.snapshot().selected_w == std::nullopt);
}

TEST_CASE("a member acts only through its own color, leaving the other color's selection unchanged") {
    GameRoom room(make_board());
    room.add_member(1, Color::b, 10);

    room.apply_command(1, "click 0 0");

    CHECK(room.snapshot().selected_b == Position{ 0, 0 });
    CHECK(room.snapshot().selected_w == std::nullopt);
}

TEST_CASE("an unknown command line is silently ignored, leaving the selection unchanged") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);

    room.apply_command(1, "foo 1 2");

    CHECK(room.snapshot().selected_w == std::nullopt);
}

}

TEST_SUITE("GameRoom::seat_occupancy") {

TEST_CASE("a freshly constructed room has no seats occupied") {
    GameRoom room(make_board());

    SeatOccupancy occupancy = room.seat_occupancy();

    CHECK_FALSE(occupancy.white_occupied);
    CHECK_FALSE(occupancy.black_occupied);
}

TEST_CASE("a member seated as white occupies only the white seat") {
    GameRoom room(make_board());

    room.add_member(1, Color::w, 10);

    SeatOccupancy occupancy = room.seat_occupancy();
    CHECK(occupancy.white_occupied);
    CHECK_FALSE(occupancy.black_occupied);
}

TEST_CASE("a member seated as black occupies only the black seat") {
    GameRoom room(make_board());

    room.add_member(1, Color::b, 10);

    SeatOccupancy occupancy = room.seat_occupancy();
    CHECK_FALSE(occupancy.white_occupied);
    CHECK(occupancy.black_occupied);
}

TEST_CASE("a spectator occupies no seat") {
    GameRoom room(make_board());

    room.add_member(1, std::nullopt, 10);

    SeatOccupancy occupancy = room.seat_occupancy();
    CHECK_FALSE(occupancy.white_occupied);
    CHECK_FALSE(occupancy.black_occupied);
}

TEST_CASE("one member of each color occupies both seats") {
    GameRoom room(make_board());

    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    SeatOccupancy occupancy = room.seat_occupancy();
    CHECK(occupancy.white_occupied);
    CHECK(occupancy.black_occupied);
}

TEST_CASE("removing the white member frees only the white seat") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    room.remove_member(1);

    SeatOccupancy occupancy = room.seat_occupancy();
    CHECK_FALSE(occupancy.white_occupied);
    CHECK(occupancy.black_occupied);
}

}

TEST_SUITE("GameRoom::disconnect_member") {

TEST_CASE("disconnecting a seated white member keeps it in members()") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);

    room.disconnect_member(1);

    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 1);
    CHECK(members[0].id == 1);
    CHECK(members[0].color == Color::w);
    CHECK(members[0].account_id == 10);
}

TEST_CASE("disconnecting a seated player leaves the seat reported occupied") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);

    room.disconnect_member(1);

    CHECK(room.seat_occupancy().white_occupied);
}

TEST_CASE("disconnecting a spectator removes it") {
    GameRoom room(make_board());
    room.add_member(3, std::nullopt, 30);

    room.disconnect_member(3);

    CHECK(room.members().empty());
}

TEST_CASE("disconnecting an id that was never a member is a no-op") {
    GameRoom room(make_board());

    room.disconnect_member(999);

    CHECK(room.members().empty());
}

TEST_CASE("disconnecting the same seated member twice is idempotent") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);

    room.disconnect_member(1);
    room.disconnect_member(1);

    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 1);
    CHECK(members[0].id == 1);
    CHECK(members[0].color == Color::w);
    CHECK(members[0].account_id == 10);
}

}

TEST_SUITE("GameRoom::tick reconnect grace period") {

TEST_CASE("a disconnected seated player forfeits to the other color once the grace period fully elapses") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    room.disconnect_member(1);
    room.tick(constants::kReconnectGracePeriodSeconds * 1000 + 1);

    GameSnapshot snap = room.snapshot();
    CHECK(snap.is_game_over);
    CHECK(snap.winner == Color::b);
}

TEST_CASE("ticking for less than the grace period does not forfeit") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    room.disconnect_member(1);
    room.tick(constants::kReconnectGracePeriodSeconds * 1000 - 1);

    CHECK_FALSE(room.snapshot().is_game_over);
}

TEST_CASE("the grace period accumulates across multiple tick calls, forfeiting only once it crosses the threshold") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    room.disconnect_member(1);
    room.tick(constants::kReconnectGracePeriodSeconds * 1000 - 1);
    CHECK_FALSE(room.snapshot().is_game_over);

    room.tick(1);

    GameSnapshot snap = room.snapshot();
    CHECK(snap.is_game_over);
    CHECK(snap.winner == Color::b);
}

TEST_CASE("ticking again after a forfeit already happened does not call forfeit again or change the winner") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    room.disconnect_member(1);
    room.tick(constants::kReconnectGracePeriodSeconds * 1000 + 1);
    REQUIRE(room.snapshot().winner == Color::b);

    room.tick(constants::kReconnectGracePeriodSeconds * 1000);

    GameSnapshot snap = room.snapshot();
    CHECK(snap.is_game_over);
    CHECK(snap.winner == Color::b);
}

TEST_CASE("when both seats disconnect, the one whose grace period elapses first forfeits to the other") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    room.disconnect_member(1);
    room.tick(1000);
    room.disconnect_member(2);
    room.tick(constants::kReconnectGracePeriodSeconds * 1000);

    GameSnapshot snap = room.snapshot();
    CHECK(snap.is_game_over);
    CHECK(snap.winner == Color::b);
    CHECK(room.members().empty());
}

TEST_CASE("a spectator disconnecting has no bearing on any grace-period timer") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);
    room.add_member(3, std::nullopt, 30);

    room.disconnect_member(3);
    room.tick(constants::kReconnectGracePeriodSeconds * 1000 + 1);

    CHECK_FALSE(room.snapshot().is_game_over);
}

}

TEST_SUITE("GameRoom::try_reconnect") {

TEST_CASE("reconnecting a disconnected seated member restores it under the new connection id") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.disconnect_member(1);

    std::optional<Color> result = room.try_reconnect(2, 10);

    REQUIRE(result == Color::w);
    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 1);
    CHECK(members[0].id == 2);
    CHECK(members[0].color == Color::w);
    CHECK(members[0].account_id == 10);
    CHECK_FALSE(find_member(members, 1).has_value());
    CHECK(room.seat_occupancy().white_occupied);
}

TEST_CASE("reconnecting with an account_id that has no member anywhere returns nullopt") {
    GameRoom room(make_board());

    std::optional<Color> result = room.try_reconnect(2, 999);

    CHECK(result == std::nullopt);
    CHECK(room.members().empty());
}

TEST_CASE("reconnecting with an account_id whose member is currently connected (not disconnected) returns nullopt and leaves it untouched") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);

    std::optional<Color> result = room.try_reconnect(2, 10);

    CHECK(result == std::nullopt);
    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 1);
    CHECK(members[0].id == 1);
    CHECK(members[0].color == Color::w);
    CHECK(members[0].account_id == 10);
}

TEST_CASE("reconnecting with an account_id that belongs to a spectator returns nullopt") {
    GameRoom room(make_board());
    room.add_member(3, std::nullopt, 30);

    std::optional<Color> result = room.try_reconnect(4, 30);

    CHECK(result == std::nullopt);
    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 1);
    CHECK(members[0].id == 3);
    CHECK(members[0].color == std::nullopt);
    CHECK(members[0].account_id == 30);
}

TEST_CASE("reconnecting one of two disconnected members only restores that one") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);
    room.disconnect_member(1);
    room.disconnect_member(2);

    std::optional<Color> result = room.try_reconnect(3, 10);

    REQUIRE(result == Color::w);
    std::vector<Member> members = room.members();
    REQUIRE(members.size() == 2);

    std::optional<Member> reconnected = find_member(members, 3);
    REQUIRE(reconnected.has_value());
    CHECK(reconnected->color == Color::w);
    CHECK(reconnected->account_id == 10);

    std::optional<Member> still_disconnected = find_member(members, 2);
    REQUIRE(still_disconnected.has_value());
    CHECK(still_disconnected->color == Color::b);
    CHECK(still_disconnected->account_id == 20);
    CHECK(still_disconnected->disconnected);
}

TEST_CASE("a successful reconnect cancels the pending forfeit") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);
    room.disconnect_member(1);

    room.try_reconnect(3, 10);
    room.tick(constants::kReconnectGracePeriodSeconds * 1000 + 1);

    CHECK_FALSE(room.snapshot().is_game_over);
}

}

TEST_SUITE("GameRoom::take_finished_result") {

TEST_CASE("a king-capture win reports the capturing side's member as winner") {
    GameRoom room(Parser::parse_board({
        "wR . bK",
        ".  wK .",
    }));
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    room.apply_command(1, "click 0 0");
    room.apply_command(1, "click 2 0");
    room.tick(static_cast<int>(GameEngine::kDefaultMoveMsPerCell) * 2);

    REQUIRE(room.snapshot().is_game_over);
    std::optional<GameResult> result = room.take_finished_result();
    REQUIRE(result.has_value());
    CHECK(result->winner_account_id == 10);
    CHECK(result->loser_account_id == 20);
}

TEST_CASE("two kings captured in the same tick report no finished result, a draw is not lost") {
    GameRoom room(Parser::parse_board({
        "wR . bK",
        ".  .  .",
        "bR . wK",
    }));
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    room.apply_command(1, "click 0 0");
    room.apply_command(1, "click 2 0");
    room.apply_command(2, "click 0 2");
    room.apply_command(2, "click 2 2");
    room.tick(static_cast<int>(GameEngine::kDefaultMoveMsPerCell) * 2);

    REQUIRE(room.snapshot().is_game_over);
    CHECK_FALSE(room.take_finished_result().has_value());
}

TEST_CASE("a disconnect-forfeit win names the surviving member as winner and the disconnected member as loser") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    room.disconnect_member(1);
    room.tick(constants::kReconnectGracePeriodSeconds * 1000 + 1);

    std::optional<GameResult> result = room.take_finished_result();
    REQUIRE(result.has_value());
    CHECK(result->winner_account_id == 20);
    CHECK(result->loser_account_id == 10);
}

TEST_CASE("take_finished_result returns the result once, then nullopt on the second call") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    room.disconnect_member(1);
    room.tick(constants::kReconnectGracePeriodSeconds * 1000 + 1);

    CHECK(room.take_finished_result().has_value());
    CHECK_FALSE(room.take_finished_result().has_value());
}

TEST_CASE("a game still in progress reports no finished result") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    CHECK_FALSE(room.take_finished_result().has_value());
}

TEST_CASE("when both seats disconnect, the result names the surviving forfeit winner and loser even though members() may have lost the losing row") {
    GameRoom room(make_board());
    room.add_member(1, Color::w, 10);
    room.add_member(2, Color::b, 20);

    room.disconnect_member(1);
    room.tick(1000);
    room.disconnect_member(2);
    room.tick(constants::kReconnectGracePeriodSeconds * 1000);

    REQUIRE(room.snapshot().is_game_over);
    std::optional<GameResult> result = room.take_finished_result();
    REQUIRE(result.has_value());
    CHECK(result->winner_account_id == 20);
    CHECK(result->loser_account_id == 10);
}

}
