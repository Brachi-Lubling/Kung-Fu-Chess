#include "ThirdParty/doctest.h"

#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "allocator/InMemoryInstanceDirectory.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "auth/InMemoryAccountStore.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "server/GameServer.h"
#include "protocol/Parser.h"

namespace {

Board make_board() {
    return Parser::parse_board({
        "bR bN .",
        ".  .  .",
        "wR .  wN",
    });
}

struct Published {
    std::string room_id;
    std::string payload;
};

class RecordingPublisher {
public:
    GameServer::SnapshotPublisher as_publisher() {
        return [this](const std::string& room_id, const GameRoom&, const std::string& payload) {
            std::lock_guard<std::mutex> lock(mutex_);
            calls_.push_back(Published{ room_id, payload });
        };
    }

    template <typename Predicate>
    bool wait_until(std::chrono::milliseconds timeout, Predicate predicate) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        do {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (predicate(calls_)) {
                    return true;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        } while (std::chrono::steady_clock::now() < deadline);
        return false;
    }

    std::vector<Published> calls() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return calls_;
    }

private:
    mutable std::mutex mutex_;
    std::vector<Published> calls_;
};

constexpr std::chrono::milliseconds kWaitTimeout{ 2000 };

}

TEST_SUITE("GameServer::SnapshotPublisher") {

TEST_CASE("a ticking room's snapshot is published with its room_id and a parseable JSON payload") {
    RecordingPublisher recorder;
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, GameEngine::kDefaultMoveMsPerCell,
                       [](const std::string&, GameRoom& room, int milliseconds) { room.tick(milliseconds); },
                       recorder.as_publisher());

    server.apply_command("ROOM1", "print board");
    server.start(0);

    REQUIRE(recorder.wait_until(kWaitTimeout, [](const std::vector<Published>& calls) { return !calls.empty(); }));
    server.stop();

    std::vector<Published> calls = recorder.calls();
    CHECK(calls[0].room_id == "ROOM1");
    REQUIRE(nlohmann::json::accept(calls[0].payload));
    nlohmann::json json = nlohmann::json::parse(calls[0].payload);
    CHECK(json["board_width"] == 3);
    CHECK(json["board_height"] == 3);
}

TEST_CASE("two distinct rooms are each published under their own room_id") {
    RecordingPublisher recorder;
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, GameEngine::kDefaultMoveMsPerCell,
                       [](const std::string&, GameRoom& room, int milliseconds) { room.tick(milliseconds); },
                       recorder.as_publisher());

    server.apply_command("ROOM_A", "print board");
    server.apply_command("ROOM_B", "print board");
    server.start(0);

    REQUIRE(recorder.wait_until(kWaitTimeout, [](const std::vector<Published>& calls) {
        bool saw_a = false;
        bool saw_b = false;
        for (const Published& call : calls) {
            saw_a = saw_a || call.room_id == "ROOM_A";
            saw_b = saw_b || call.room_id == "ROOM_B";
        }
        return saw_a && saw_b;
    }));
    server.stop();
}

}
