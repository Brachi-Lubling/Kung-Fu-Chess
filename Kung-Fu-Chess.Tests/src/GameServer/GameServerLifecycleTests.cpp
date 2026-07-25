#include "ThirdParty/doctest.h"

#include <chrono>
#include <optional>
#include <string>
#include <thread>

#include "Constants.h"
#include "engine/GameEngine.h"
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

} // namespace

// GameServer::apply_command's acting_color defaults to white, so these tests act through
// white's own pieces (wR at (0,2)) without needing to pass it explicitly.

TEST_SUITE("GameServer::start/stop") {

TEST_CASE("start then stop returns promptly without hanging or crashing") {
    GameServer server(":memory:", make_board);

    server.start(0);
    server.stop();

    // No apply_command was ever sent, so this room was never created.
    CHECK_FALSE(server.snapshot(kTestRoomId).has_value());
}

TEST_CASE("a command applied while the tick thread is running is eventually reflected in snapshot") {
    GameServer server(":memory:", make_board);

    server.start(0);
    server.apply_command(kTestRoomId, "click 0 2"); // select wR at (0,2)
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    server.stop();

    CHECK(server.snapshot(kTestRoomId)->selected_w == Position{ 0, 2 });
}

TEST_CASE("the tick thread advances the clock on its own with no external tick call") {
    const long long move_ms_per_cell = 100; // small, so the test proves this in tens of ms, not over a second
    GameServer server(":memory:", make_board, move_ms_per_cell);

    server.start(0);
    server.apply_command(kTestRoomId, "click 0 2"); // select wR at (0,2)
    server.apply_command(kTestRoomId, "click 0 1"); // move up to (0,1); 1 cell of travel time
    std::this_thread::sleep_for(std::chrono::milliseconds(move_ms_per_cell + 100));
    server.stop();

    std::optional<PieceSnapshot> wr = find_piece(server.snapshot(kTestRoomId).value(), Color::w, PieceType::R);
    REQUIRE(wr.has_value());
    CHECK(wr->pixels_location.x == 0);
    CHECK(wr->pixels_location.y == constants::kCellSizePx);
}

TEST_CASE("stop is idempotent when called twice in a row") {
    GameServer server(":memory:", make_board);

    server.start(0);
    server.stop();
    server.stop();

    // No apply_command was ever sent, so this room was never created.
    CHECK_FALSE(server.snapshot(kTestRoomId).has_value());
}

TEST_CASE("a server that goes out of scope while still running tears down cleanly") {
    {
        GameServer server(":memory:", make_board);
        server.start(0);
    }

    CHECK(true);
}

TEST_CASE("stop joins every partition's tick thread, not just one") {
    GameServer server(":memory:", make_board);

    server.start(0);
    // Room ids "room-0".."room-11" (3 * kTickThreadCount) guarantee every
    // partition owns at least one room, regardless of how std::hash<std::string>
    // happens to distribute them.
    for (int i = 0; i < 3 * constants::kTickThreadCount; ++i) {
        server.apply_command("room-" + std::to_string(i), "click 0 2");
    }
    server.stop();

    CHECK(true);
}

TEST_CASE("many rooms spanning every partition tick independently with no cross-contamination") {
    const long long move_ms_per_cell = 100; // small, so the test proves this in tens of ms, not over a second
    GameServer server(":memory:", make_board, move_ms_per_cell);
    const int room_count = 3 * constants::kTickThreadCount;

    server.start(0);
    for (int i = 0; i < room_count; ++i) {
        const std::string room_id = "room-" + std::to_string(i);
        server.apply_command(room_id, "click 0 2"); // select wR at (0,2)
        server.apply_command(room_id, "click 0 1"); // move up to (0,1); 1 cell of travel time
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(move_ms_per_cell + 100));
    server.stop();

    for (int i = 0; i < room_count; ++i) {
        const std::string room_id = "room-" + std::to_string(i);
        std::optional<PieceSnapshot> wr = find_piece(server.snapshot(room_id).value(), Color::w, PieceType::R);
        REQUIRE(wr.has_value());
        CHECK(wr->pixels_location.x == 0);
        CHECK(wr->pixels_location.y == constants::kCellSizePx);
    }
}

TEST_CASE("creating many rooms while tick threads are already running doesn't crash or corrupt state") {
    GameServer server(":memory:", make_board);
    const int room_count = 20;

    server.start(0);
    for (int i = 0; i < room_count; ++i) {
        server.apply_command("fresh-room-" + std::to_string(i), "click 0 2"); // select wR at (0,2)
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    server.stop();

    for (int i = 0; i < room_count; ++i) {
        const std::string room_id = "fresh-room-" + std::to_string(i);
        CHECK(server.snapshot(room_id)->selected_w == Position{ 0, 2 });
    }
}

}
