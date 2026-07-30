#include "ThirdParty/doctest.h"

#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "allocator/InMemoryInstanceDirectory.h"
#include "auth/AuthCommand.h"
#include "auth/AuthReply.h"
#include "lobby/InMemoryMatchHandoffStore.h"
#include "auth/InMemoryAccountStore.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "server/GameServer.h"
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

struct Sent {
    ConnectionId connection_id;
    std::string line;
};

class RecordingReplySender {
public:
    GameServer::ReplySender as_reply_sender() {
        return [this](ConnectionId id, const std::string& line) {
            std::lock_guard<std::mutex> lock(mutex_);
            calls_.push_back({ id, line });
        };
    }

    std::vector<Sent> calls() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return calls_;
    }

private:
    mutable std::mutex mutex_;
    std::vector<Sent> calls_;
};

}

TEST_SUITE("GameServer::ReplySender") {

TEST_CASE("a successful registration is sent through the injected ReplySender, not a real socket") {
    RecordingReplySender recorder;
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, GameEngine::kDefaultMoveMsPerCell,
                       [](const std::string&, GameRoom& room, int milliseconds) { room.tick(milliseconds); }, nullptr,
                       "local", constants::kServerHost, constants::kServerPort, recorder.as_reply_sender());

    server.handle_line(1, AuthCommand::register_account("brachi", "secret").to_line());

    REQUIRE(recorder.calls().size() == 1);
    CHECK(recorder.calls()[0].connection_id == 1);
    std::optional<AuthReply> reply = AuthReply::from_line(recorder.calls()[0].line);
    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::ok);
}

TEST_CASE("replies for different connections carry their own connection_id") {
    RecordingReplySender recorder;
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board, GameEngine::kDefaultMoveMsPerCell,
                       [](const std::string&, GameRoom& room, int milliseconds) { room.tick(milliseconds); }, nullptr,
                       "local", constants::kServerHost, constants::kServerPort, recorder.as_reply_sender());

    server.handle_line(1, AuthCommand::register_account("a", "secret").to_line());
    server.handle_line(2, AuthCommand::register_account("b", "secret").to_line());

    REQUIRE(recorder.calls().size() == 2);
    CHECK(recorder.calls()[0].connection_id == 1);
    CHECK(recorder.calls()[1].connection_id == 2);
}

}

TEST_SUITE("GameServer::start_ticking") {

TEST_CASE("start_ticking advances rooms without ever opening a socket") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);

    server.apply_command("ROOM1", "click 0 2");
    server.start_ticking();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    server.stop();

    CHECK(server.port() == 0);
    CHECK(server.snapshot("ROOM1")->selected_w == Position{ 0, 2 });
}

TEST_CASE("stop after start_ticking is idempotent when called twice") {
    InMemoryAccountStore accounts;
    InMemoryInstanceDirectory instances;
    InMemoryMatchHandoffStore handoffs;
    InMemoryMatchmaker matchmaker(instances, constants::kCapacityPerInstance);
    GameServer server(accounts, instances, handoffs, matchmaker, make_board);

    server.start_ticking();
    server.stop();
    server.stop();

    CHECK(true);
}

}
