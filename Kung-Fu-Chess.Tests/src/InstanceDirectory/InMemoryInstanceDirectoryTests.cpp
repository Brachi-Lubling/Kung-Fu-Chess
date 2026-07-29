#include "ThirdParty/doctest.h"

#include "allocator/InMemoryInstanceDirectory.h"

#include <algorithm>
#include <optional>

namespace {

std::optional<InstanceLoad> load_of(const std::vector<InstanceLoad>& instances, const std::string& instance_id) {
    auto it = std::find_if(instances.begin(), instances.end(),
                            [&](const InstanceLoad& load) { return load.instance_id == instance_id; });
    if (it == instances.end()) {
        return std::nullopt;
    }
    return *it;
}

}

TEST_SUITE("InMemoryInstanceDirectory") {

TEST_CASE("a directory with nothing reported yet has no live instances") {
    InMemoryInstanceDirectory directory;

    CHECK(directory.live_instances().empty());
}

TEST_CASE("reporting one instance's heartbeat makes it the sole live instance with its reported load") {
    InMemoryInstanceDirectory directory;

    directory.report_heartbeat("local", "localhost", 9002, 3);

    std::vector<InstanceLoad> instances = directory.live_instances();
    REQUIRE(instances.size() == 1);
    CHECK(instances[0].instance_id == "local");
    CHECK(instances[0].active_rooms == 3);
}

TEST_CASE("a heartbeat with zero active rooms still counts as a live instance") {
    InMemoryInstanceDirectory directory;

    directory.report_heartbeat("local", "localhost", 9002, 0);

    std::optional<InstanceLoad> load = load_of(directory.live_instances(), "local");
    REQUIRE(load.has_value());
    CHECK(load->active_rooms == 0);
}

TEST_CASE("re-reporting the same instance id updates its load instead of duplicating the entry") {
    InMemoryInstanceDirectory directory;
    directory.report_heartbeat("local", "localhost", 9002, 3);

    directory.report_heartbeat("local", "localhost", 9002, 7);

    std::vector<InstanceLoad> instances = directory.live_instances();
    REQUIRE(instances.size() == 1);
    CHECK(instances[0].active_rooms == 7);
}

TEST_CASE("two distinct instance ids both appear as separate live instances") {
    InMemoryInstanceDirectory directory;

    directory.report_heartbeat("a", "localhost", 9002, 2);
    directory.report_heartbeat("b", "localhost", 9003, 5);

    std::vector<InstanceLoad> instances = directory.live_instances();
    REQUIRE(instances.size() == 2);
    CHECK(load_of(instances, "a")->active_rooms == 2);
    CHECK(load_of(instances, "b")->active_rooms == 5);
}

TEST_CASE("updating one instance's load leaves another instance's load untouched") {
    InMemoryInstanceDirectory directory;
    directory.report_heartbeat("a", "localhost", 9002, 2);
    directory.report_heartbeat("b", "localhost", 9003, 5);

    directory.report_heartbeat("a", "localhost", 9002, 9);

    std::vector<InstanceLoad> instances = directory.live_instances();
    CHECK(load_of(instances, "a")->active_rooms == 9);
    CHECK(load_of(instances, "b")->active_rooms == 5);
}

TEST_CASE("a heartbeat stores the instance's host and port alongside its load") {
    InMemoryInstanceDirectory directory;

    directory.report_heartbeat("a", "localhost", 9002, 3);

    std::optional<InstanceLoad> load = load_of(directory.live_instances(), "a");
    REQUIRE(load.has_value());
    CHECK(load->host == "localhost");
    CHECK(load->port == 9002);
}

TEST_CASE("re-reporting an instance with a different address overwrites the address, not just the load") {
    InMemoryInstanceDirectory directory;
    directory.report_heartbeat("a", "localhost", 9002, 3);

    directory.report_heartbeat("a", "localhost", 9003, 5);

    std::vector<InstanceLoad> instances = directory.live_instances();
    REQUIRE(instances.size() == 1);
    CHECK(instances[0].port == 9003);
    CHECK(instances[0].active_rooms == 5);
}

TEST_CASE("two instances retain their own independent addresses") {
    InMemoryInstanceDirectory directory;

    directory.report_heartbeat("a", "localhost", 9002, 1);
    directory.report_heartbeat("b", "localhost", 9003, 2);

    std::vector<InstanceLoad> instances = directory.live_instances();
    CHECK(load_of(instances, "a")->port == 9002);
    CHECK(load_of(instances, "b")->port == 9003);
}

}
