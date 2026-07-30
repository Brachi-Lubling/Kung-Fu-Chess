#include "ThirdParty/doctest.h"

#include "gateway/GatewayServer.h"

#include <vector>

#include "allocator/InMemoryInstanceDirectory.h"
#include "lobby/LobbyCommand.h"
#include "lobby/LobbyReply.h"

namespace {

struct ForwardedLine {
    std::string instance_id;
    ConnectionId connection_id;
    std::string line;
};

struct DeliveredLine {
    ConnectionId connection_id;
    std::string line;
};

class Recorder {
public:
    GatewayServer::ForwardFn forward_fn() {
        return [this](const std::string& instance_id, ConnectionId id, const std::string& line) {
            forwarded.push_back({ instance_id, id, line });
        };
    }

    GatewayServer::DeliverFn deliver_fn() {
        return [this](ConnectionId id, const std::string& line) { delivered.push_back({ id, line }); };
    }

    std::vector<ForwardedLine> forwarded;
    std::vector<DeliveredLine> delivered;
};

constexpr int kCapacity = 20;

}

TEST_SUITE("GatewayServer::handle_client_line") {

TEST_CASE("a fresh connection's first line picks a live instance and forwards to it") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "h1", 9002, 0);
    Recorder recorder;
    GatewayServer gateway(instances, recorder.forward_fn(), recorder.deliver_fn(), kCapacity);

    gateway.handle_client_line(1, "login u p");

    REQUIRE(recorder.forwarded.size() == 1);
    CHECK(recorder.forwarded[0].instance_id == "local");
    CHECK(recorder.forwarded[0].connection_id == 1);
    CHECK(recorder.forwarded[0].line == "login u p");
}

TEST_CASE("a second line from an already-routed connection reuses the same instance without re-picking") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "h1", 9002, 0);
    Recorder recorder;
    GatewayServer gateway(instances, recorder.forward_fn(), recorder.deliver_fn(), kCapacity);
    gateway.handle_client_line(1, "login u p");

    instances.report_heartbeat("shard-2", "h2", 9003, 0);
    gateway.handle_client_line(1, "play");

    REQUIRE(recorder.forwarded.size() == 2);
    CHECK(recorder.forwarded[1].instance_id == "local");
}

TEST_CASE("when no instance is live, a client line is silently dropped") {
    InMemoryInstanceDirectory instances;
    Recorder recorder;
    GatewayServer gateway(instances, recorder.forward_fn(), recorder.deliver_fn(), kCapacity);

    gateway.handle_client_line(1, "login u p");

    CHECK(recorder.forwarded.empty());
}

}

TEST_SUITE("GatewayServer::handle_shard_reply") {

TEST_CASE("a non-redirect reply is delivered to the client unchanged") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "h1", 9002, 0);
    Recorder recorder;
    GatewayServer gateway(instances, recorder.forward_fn(), recorder.deliver_fn(), kCapacity);
    gateway.handle_client_line(1, "login u p");

    gateway.handle_shard_reply("local", 1, LobbyReply::searching().to_line());

    REQUIRE(recorder.delivered.size() == 1);
    CHECK(recorder.delivered[0].connection_id == 1);
    CHECK(recorder.delivered[0].line == LobbyReply::searching().to_line());
}

TEST_CASE("a redirect reply re-routes the connection and sends resume instead of reaching the client") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "h1", 9002, 0);
    Recorder recorder;
    GatewayServer gateway(instances, recorder.forward_fn(), recorder.deliver_fn(), kCapacity);
    gateway.handle_client_line(1, "play");
    // Registered only after the initial pick, so it can't race with choose_instance's
    // scan order for that first pick (InMemoryInstanceDirectory iterates a hash map).
    instances.report_heartbeat("shard-2", "h2", 9003, 0);

    gateway.handle_shard_reply("local", 1, LobbyReply::redirect("R1", "h2", 9003).to_line());

    CHECK(recorder.delivered.empty());
    REQUIRE(recorder.forwarded.size() == 2);
    CHECK(recorder.forwarded[1].instance_id == "shard-2");
    CHECK(recorder.forwarded[1].connection_id == 1);
    CHECK(recorder.forwarded[1].line == LobbyCommand::resume("R1").to_line());
}

TEST_CASE("after a redirect, a subsequent client line forwards to the new instance") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "h1", 9002, 0);
    Recorder recorder;
    GatewayServer gateway(instances, recorder.forward_fn(), recorder.deliver_fn(), kCapacity);
    gateway.handle_client_line(1, "play");
    instances.report_heartbeat("shard-2", "h2", 9003, 0);
    gateway.handle_shard_reply("local", 1, LobbyReply::redirect("R1", "h2", 9003).to_line());

    gateway.handle_client_line(1, "click 3 4");

    REQUIRE(recorder.forwarded.size() == 3);
    CHECK(recorder.forwarded[2].instance_id == "shard-2");
    CHECK(recorder.forwarded[2].line == "click 3 4");
}

TEST_CASE("a redirect naming an address with no matching live instance is delivered to the client as-is") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "h1", 9002, 0);
    Recorder recorder;
    GatewayServer gateway(instances, recorder.forward_fn(), recorder.deliver_fn(), kCapacity);
    gateway.handle_client_line(1, "play");

    const LobbyReply redirect = LobbyReply::redirect("R1", "unknown-host", 9999);
    gateway.handle_shard_reply("local", 1, redirect.to_line());

    REQUIRE(recorder.delivered.size() == 1);
    CHECK(recorder.delivered[0].line == redirect.to_line());
}

TEST_CASE("a reply from an instance the connection is no longer routed to is ignored") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "h1", 9002, 0);
    instances.report_heartbeat("shard-2", "h2", 9003, 0);
    Recorder recorder;
    GatewayServer gateway(instances, recorder.forward_fn(), recorder.deliver_fn(), kCapacity);
    gateway.handle_client_line(1, "play");
    gateway.handle_shard_reply("local", 1, LobbyReply::redirect("R1", "h2", 9003).to_line());
    recorder.delivered.clear();

    gateway.handle_shard_reply("local", 1, LobbyReply::searching().to_line());

    CHECK(recorder.delivered.empty());
}

}

TEST_SUITE("GatewayServer::handle_client_disconnect") {

TEST_CASE("disconnecting a routed connection forwards the sentinel to its instance and forgets the route") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "h1", 9002, 0);
    Recorder recorder;
    GatewayServer gateway(instances, recorder.forward_fn(), recorder.deliver_fn(), kCapacity);
    gateway.handle_client_line(1, "login u p");

    gateway.handle_client_disconnect(1);

    REQUIRE(recorder.forwarded.size() == 2);
    CHECK(recorder.forwarded[1].instance_id == "local");
    CHECK(recorder.forwarded[1].connection_id == 1);
    CHECK(recorder.forwarded[1].line == constants::kDisconnectSentinel);
}

TEST_CASE("disconnecting a never-routed connection is a safe no-op that forwards nothing") {
    InMemoryInstanceDirectory instances;
    Recorder recorder;
    GatewayServer gateway(instances, recorder.forward_fn(), recorder.deliver_fn(), kCapacity);

    gateway.handle_client_disconnect(1);

    CHECK(recorder.forwarded.empty());
}

TEST_CASE("a connection re-appearing after disconnect is treated as fresh and re-picks an instance") {
    InMemoryInstanceDirectory instances;
    instances.report_heartbeat("local", "h1", 9002, 0);
    Recorder recorder;
    GatewayServer gateway(instances, recorder.forward_fn(), recorder.deliver_fn(), kCapacity);
    gateway.handle_client_line(1, "login u p");
    gateway.handle_client_disconnect(1);

    gateway.handle_client_line(1, "login u p");

    REQUIRE(recorder.forwarded.size() == 3);
    CHECK(recorder.forwarded[2].instance_id == "local");
}

}
