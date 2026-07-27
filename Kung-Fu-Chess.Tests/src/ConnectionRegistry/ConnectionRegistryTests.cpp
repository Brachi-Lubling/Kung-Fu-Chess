#include "ThirdParty/doctest.h"

#include <memory>
#include <optional>
#include <thread>
#include <vector>

#include "server/ConnectionRegistry.h"

namespace {

bool same_hdl(websocketpp::connection_hdl a, websocketpp::connection_hdl b) {
    return !a.owner_before(b) && !b.owner_before(a);
}

}

TEST_SUITE("ConnectionRegistry::open/close") {

TEST_CASE("opening two connections returns two distinct ids") {
    ConnectionRegistry registry;
    auto anchor_a = std::make_shared<int>();
    auto anchor_b = std::make_shared<int>();

    ConnectionId id_a = registry.open(websocketpp::connection_hdl(anchor_a));
    ConnectionId id_b = registry.open(websocketpp::connection_hdl(anchor_b));

    CHECK(id_a != id_b);
}

TEST_CASE("a freshly opened connection's session is empty") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);

    registry.open(hdl);

    std::optional<ConnectionRegistry::Connection> conn = registry.find(hdl);
    REQUIRE(conn.has_value());
    CHECK(conn->session.room_id == std::nullopt);
    CHECK(conn->session.account_id == std::nullopt);
}

TEST_CASE("closing a roomless connection reports no room_id") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);

    std::optional<ConnectionRegistry::ClosedConnection> closed = registry.close(hdl);

    REQUIRE(closed.has_value());
    CHECK(closed->room_id == std::nullopt);
}

TEST_CASE("closing a connection with a room assigned reports that room_id") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);
    registry.set_room_id(hdl, "R1");

    std::optional<ConnectionRegistry::ClosedConnection> closed = registry.close(hdl);

    REQUIRE(closed.has_value());
    CHECK(closed->room_id == "R1");
}

TEST_CASE("closing a never-opened hdl is a safe no-op") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);

    CHECK(registry.close(hdl) == std::nullopt);
}

TEST_CASE("closing an already-closed connection again returns nullopt") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);
    registry.close(hdl);

    CHECK(registry.close(hdl) == std::nullopt);
}

TEST_CASE("find after close returns nullopt") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);

    registry.close(hdl);

    CHECK(registry.find(hdl) == std::nullopt);
}

}

TEST_SUITE("ConnectionRegistry::session mutation") {

TEST_CASE("set_account_id is reflected in find") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);

    registry.set_account_id(hdl, 42);

    CHECK(registry.find(hdl)->session.account_id == 42);
}

TEST_CASE("set_room_id is reflected in find") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);

    registry.set_room_id(hdl, "R1");

    CHECK(registry.find(hdl)->session.room_id == "R1");
}

TEST_CASE("set_account_id on a never-opened hdl is a safe no-op") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);

    registry.set_account_id(hdl, 42);

    CHECK(registry.find(hdl) == std::nullopt);
}

TEST_CASE("set_room_id on a never-opened hdl is a safe no-op") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);

    registry.set_room_id(hdl, "R1");

    CHECK(registry.find(hdl) == std::nullopt);
}

}

TEST_SUITE("ConnectionRegistry::hdl_for / hdl_for_account") {

TEST_CASE("hdl_for resolves an open connection's id back to its hdl") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    ConnectionId id = registry.open(hdl);

    std::optional<websocketpp::connection_hdl> resolved = registry.hdl_for(id);

    REQUIRE(resolved.has_value());
    CHECK(same_hdl(*resolved, hdl));
}

TEST_CASE("hdl_for returns nullopt once that connection has closed") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    ConnectionId id = registry.open(hdl);
    registry.close(hdl);

    CHECK(registry.hdl_for(id) == std::nullopt);
}

TEST_CASE("hdl_for_account finds the open connection with a matching account_id") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);
    registry.set_account_id(hdl, 42);

    std::optional<websocketpp::connection_hdl> resolved = registry.hdl_for_account(42);

    REQUIRE(resolved.has_value());
    CHECK(same_hdl(*resolved, hdl));
}

TEST_CASE("hdl_for_account returns nullopt when no connection matches") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);
    registry.set_account_id(hdl, 42);

    CHECK(registry.hdl_for_account(99) == std::nullopt);
}

TEST_CASE("hdl_for_account returns nullopt after that connection closes") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);
    registry.set_account_id(hdl, 42);
    registry.close(hdl);

    CHECK(registry.hdl_for_account(42) == std::nullopt);
}

TEST_CASE("hdl_for_account distinguishes among multiple live entries") {
    ConnectionRegistry registry;
    auto anchor_a = std::make_shared<int>();
    auto anchor_b = std::make_shared<int>();
    websocketpp::connection_hdl hdl_a(anchor_a);
    websocketpp::connection_hdl hdl_b(anchor_b);
    registry.open(hdl_a);
    registry.open(hdl_b);

    registry.set_account_id(hdl_a, 1);
    registry.set_account_id(hdl_b, 2);

    std::optional<websocketpp::connection_hdl> resolved_a = registry.hdl_for_account(1);
    std::optional<websocketpp::connection_hdl> resolved_b = registry.hdl_for_account(2);
    REQUIRE(resolved_a.has_value());
    REQUIRE(resolved_b.has_value());
    CHECK(same_hdl(*resolved_a, hdl_a));
    CHECK(same_hdl(*resolved_b, hdl_b));
}

TEST_CASE("closing a connection that never set an account_id is a safe no-op") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);

    registry.close(hdl);

    CHECK(registry.hdl_for_account(1) == std::nullopt);
}

TEST_CASE("set_account_id with a duplicate account_id, last write wins") {
    ConnectionRegistry registry;
    auto anchor_a = std::make_shared<int>();
    auto anchor_b = std::make_shared<int>();
    websocketpp::connection_hdl hdl_a(anchor_a);
    websocketpp::connection_hdl hdl_b(anchor_b);
    registry.open(hdl_a);
    registry.open(hdl_b);

    registry.set_account_id(hdl_a, 1);
    registry.set_account_id(hdl_b, 1);

    std::optional<websocketpp::connection_hdl> resolved = registry.hdl_for_account(1);
    REQUIRE(resolved.has_value());
    CHECK(same_hdl(*resolved, hdl_b));
}

TEST_CASE("closing the older of two same-account connections doesn't clobber the newer one's mapping") {
    ConnectionRegistry registry;
    auto anchor_a = std::make_shared<int>();
    auto anchor_b = std::make_shared<int>();
    websocketpp::connection_hdl hdl_a(anchor_a);
    websocketpp::connection_hdl hdl_b(anchor_b);
    registry.open(hdl_a);
    registry.open(hdl_b);
    registry.set_account_id(hdl_a, 1);
    registry.set_account_id(hdl_b, 1);

    registry.close(hdl_a);

    std::optional<websocketpp::connection_hdl> resolved = registry.hdl_for_account(1);
    REQUIRE(resolved.has_value());
    CHECK(same_hdl(*resolved, hdl_b));
}

TEST_CASE("closing both same-account connections in order leaves no mapping behind") {
    ConnectionRegistry registry;
    auto anchor_a = std::make_shared<int>();
    auto anchor_b = std::make_shared<int>();
    websocketpp::connection_hdl hdl_a(anchor_a);
    websocketpp::connection_hdl hdl_b(anchor_b);
    registry.open(hdl_a);
    registry.open(hdl_b);
    registry.set_account_id(hdl_a, 1);
    registry.set_account_id(hdl_b, 1);

    registry.close(hdl_a);
    registry.close(hdl_b);

    CHECK(registry.hdl_for_account(1) == std::nullopt);
}

TEST_CASE("closing the newer of two same-account connections first, then the older, leaves no mapping behind") {
    ConnectionRegistry registry;
    auto anchor_a = std::make_shared<int>();
    auto anchor_b = std::make_shared<int>();
    websocketpp::connection_hdl hdl_a(anchor_a);
    websocketpp::connection_hdl hdl_b(anchor_b);
    registry.open(hdl_a);
    registry.open(hdl_b);
    registry.set_account_id(hdl_a, 1);
    registry.set_account_id(hdl_b, 1);

    registry.close(hdl_b);
    CHECK(registry.hdl_for_account(1) == std::nullopt);

    registry.close(hdl_a);
    CHECK(registry.hdl_for_account(1) == std::nullopt);
}

TEST_CASE("re-authenticating a connection to a new account_id retires the old account_id's mapping") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);

    registry.set_account_id(hdl, 1);
    registry.set_account_id(hdl, 2);

    CHECK(registry.hdl_for_account(1) == std::nullopt);
    std::optional<websocketpp::connection_hdl> resolved = registry.hdl_for_account(2);
    REQUIRE(resolved.has_value());
    CHECK(same_hdl(*resolved, hdl));
}

}

TEST_SUITE("ConnectionRegistry::concurrency") {

TEST_CASE("many threads opening distinct connections concurrently all get distinct ids") {
    ConnectionRegistry registry;
    const int thread_count = 8;
    std::vector<std::shared_ptr<int>> anchors(thread_count);
    for (auto& anchor : anchors) {
        anchor = std::make_shared<int>();
    }

    std::vector<ConnectionId> ids(thread_count);
    std::vector<std::thread> threads;
    for (int i = 0; i < thread_count; ++i) {
        threads.emplace_back([&registry, &anchors, &ids, i]() {
            ids[i] = registry.open(websocketpp::connection_hdl(anchors[i]));
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }

    for (int i = 0; i < thread_count; ++i) {
        for (int j = i + 1; j < thread_count; ++j) {
            CHECK(ids[i] != ids[j]);
        }
    }
}

}
