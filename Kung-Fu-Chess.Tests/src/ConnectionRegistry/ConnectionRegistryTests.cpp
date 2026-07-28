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

TEST_CASE("id_for resolves a freshly opened hdl back to the id open returned") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);

    ConnectionId id = registry.open(hdl);

    CHECK(registry.id_for(hdl) == id);
}

TEST_CASE("close returns the id that was assigned to that hdl") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    ConnectionId id = registry.open(hdl);

    CHECK(registry.close(hdl) == id);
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

TEST_CASE("id_for after close returns nullopt") {
    ConnectionRegistry registry;
    auto anchor = std::make_shared<int>();
    websocketpp::connection_hdl hdl(anchor);
    registry.open(hdl);

    registry.close(hdl);

    CHECK(registry.id_for(hdl) == std::nullopt);
}

}

TEST_SUITE("ConnectionRegistry::hdl_for") {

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

TEST_CASE("hdl_for returns nullopt for an id that was never assigned") {
    ConnectionRegistry registry;

    CHECK(registry.hdl_for(999) == std::nullopt);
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
