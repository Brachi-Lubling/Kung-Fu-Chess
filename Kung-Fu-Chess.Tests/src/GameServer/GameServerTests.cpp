#include "ThirdParty/doctest.h"

#include <optional>
#include <string>

#include "Constants.h"
#include "engine/GameEngine.h"
#include "allocator/InMemoryInstanceDirectory.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "auth/InMemoryAccountStore.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "server/GameServer.h"
#include "protocol/Parser.h"
#include "board/Position.h"

namespace {

const std::string kTestRoomId = "test-room";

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

}


TEST_SUITE("GameServer::tick") {

TEST_CASE("tick advances the clock like Controller::wait, arriving after the full travel time") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.apply_command(kTestRoomId, "click 0 2");
    server.apply_command(kTestRoomId, "click 0 1");

    server.tick(static_cast<int>(GameEngine::kDefaultMoveMsPerCell));

    std::optional<PieceSnapshot> wr = find_piece(server.snapshot(kTestRoomId).value(), Color::w, PieceType::R);
    REQUIRE(wr.has_value());
    CHECK(wr->pixels_location.x == 0);
    CHECK(wr->pixels_location.y == constants::kCellSizePx);
}

TEST_CASE("tick one millisecond short of the travel time leaves the move mid-flight") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.apply_command(kTestRoomId, "click 0 2");
    server.apply_command(kTestRoomId, "click 0 1");

    server.tick(static_cast<int>(GameEngine::kDefaultMoveMsPerCell) - 1);

    std::optional<PieceSnapshot> wr = find_piece(server.snapshot(kTestRoomId).value(), Color::w, PieceType::R);
    REQUIRE(wr.has_value());
    CHECK(wr->state == PieceState::move);
}

}

TEST_SUITE("GameServer::apply_command") {

TEST_CASE("a well-formed click line selects the piece at that cell") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);

    server.apply_command(kTestRoomId, "click 0 2");

    CHECK(server.snapshot(kTestRoomId)->selected_w == Position{ 0, 2 });
}

TEST_CASE("a well-formed jump line on an already-selected piece clears the selection") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.apply_command(kTestRoomId, "click 0 2");
    REQUIRE(server.snapshot(kTestRoomId)->selected_w == Position{ 0, 2 });

    server.apply_command(kTestRoomId, "jump 0 2");

    CHECK(server.snapshot(kTestRoomId)->selected_w == std::nullopt);
}

TEST_CASE("a wait command sent through apply_command is ignored; GameServer stays the sole clock authority") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.apply_command(kTestRoomId, "click 0 2");
    server.apply_command(kTestRoomId, "click 0 1");

    server.apply_command(kTestRoomId, "wait 1000");

    std::optional<PieceSnapshot> wr = find_piece(server.snapshot(kTestRoomId).value(), Color::w, PieceType::R);
    REQUIRE(wr.has_value());
    CHECK(wr->pixels_location.x == 0);
    CHECK(wr->pixels_location.y == 2 * constants::kCellSizePx);
    CHECK(wr->state == PieceState::move);
}

TEST_CASE("a print command is ignored") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);

    server.apply_command(kTestRoomId, "print board");

    CHECK(server.snapshot(kTestRoomId)->selected_w == std::nullopt);
    std::optional<PieceSnapshot> wr = find_piece(server.snapshot(kTestRoomId).value(), Color::w, PieceType::R);
    REQUIRE(wr.has_value());
    CHECK(wr->pixels_location.x == 0);
    CHECK(wr->pixels_location.y == 2 * constants::kCellSizePx);
    CHECK(wr->state == PieceState::idle);
}

TEST_CASE("malformed or empty input is ignored without throwing") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);

    SUBCASE("wrong arg count") {
        server.apply_command(kTestRoomId, "click 5");
    }
    SUBCASE("non-numeric args") {
        server.apply_command(kTestRoomId, "click a b");
    }
    SUBCASE("unknown command") {
        server.apply_command(kTestRoomId, "foo 1 2");
    }
    SUBCASE("blank line") {
        server.apply_command(kTestRoomId, "");
    }

    CHECK(server.snapshot(kTestRoomId)->selected_w == std::nullopt);
}

}

TEST_SUITE("GameServer::snapshot") {

TEST_CASE("a freshly created room's snapshot reflects the board it was created with") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);
    server.apply_command(kTestRoomId, "print board");

    std::optional<GameSnapshot> snap = server.snapshot(kTestRoomId);

    REQUIRE(snap.has_value());
    CHECK(snap->board_width == 3);
    CHECK(snap->board_height == 3);
    CHECK(snap->pieces.size() == 4);
    CHECK_FALSE(snap->is_game_over);
}

}
