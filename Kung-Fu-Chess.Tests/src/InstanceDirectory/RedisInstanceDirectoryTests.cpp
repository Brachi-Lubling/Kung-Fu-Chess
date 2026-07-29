#include "ThirdParty/doctest.h"

#include "allocator/RedisInstanceDirectory.h"

#include <hiredis/hiredis.h>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>

namespace {

// Opt-in only: runs against a real Redis when REDIS_TEST_URL is set
// (e.g. "localhost:56379" for the project's Docker container). Skipped
// entirely otherwise, so a normal dev build/CI run never needs a live Redis.
std::optional<std::pair<std::string, int>> test_host_port() {
    char* url = nullptr;
    size_t len = 0;
    _dupenv_s(&url, &len, "REDIS_TEST_URL");
    const std::unique_ptr<char, decltype(&free)> owned(url, &free);
    if (!owned) {
        return std::nullopt;
    }

    const std::string value(owned.get());
    const size_t colon = value.find(':');
    if (colon == std::string::npos) {
        return std::nullopt;
    }
    return std::make_pair(value.substr(0, colon), std::stoi(value.substr(colon + 1)));
}

const bool kSkipIfNoLiveRedis = !test_host_port().has_value();

void flush_redis(const std::string& host, int port) {
    redisContext* ctx = redisConnect(host.c_str(), port);
    redisReply* reply = static_cast<redisReply*>(redisCommand(ctx, "FLUSHDB"));
    freeReplyObject(reply);
    redisFree(ctx);
}

void expire_heartbeat(const std::string& host, int port, const std::string& instance_id) {
    redisContext* ctx = redisConnect(host.c_str(), port);
    redisReply* reply =
        static_cast<redisReply*>(redisCommand(ctx, "DEL kfc:instance:heartbeat:%s", instance_id.c_str()));
    freeReplyObject(reply);
    redisFree(ctx);
}

std::optional<InstanceLoad> load_of(const std::vector<InstanceLoad>& instances, const std::string& instance_id) {
    auto it = std::find_if(instances.begin(), instances.end(),
                            [&](const InstanceLoad& load) { return load.instance_id == instance_id; });
    if (it == instances.end()) {
        return std::nullopt;
    }
    return *it;
}

}

TEST_SUITE("RedisInstanceDirectory") {

TEST_CASE("a directory with nothing reported yet has no live instances" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    flush_redis(host, port);
    RedisInstanceDirectory directory(host, port);

    CHECK(directory.live_instances().empty());
}

TEST_CASE("reporting one instance's heartbeat makes it the sole live instance with its reported load" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    flush_redis(host, port);
    RedisInstanceDirectory directory(host, port);

    directory.report_heartbeat("local", "localhost", 9002, 3);

    CHECK(load_of(directory.live_instances(), "local")->active_rooms == 3);
}

TEST_CASE("re-reporting the same instance id updates its load instead of duplicating the entry" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    flush_redis(host, port);
    RedisInstanceDirectory directory(host, port);
    directory.report_heartbeat("local", "localhost", 9002, 3);

    directory.report_heartbeat("local", "localhost", 9002, 7);

    std::vector<InstanceLoad> instances = directory.live_instances();
    REQUIRE(instances.size() == 1);
    CHECK(instances[0].active_rooms == 7);
}

TEST_CASE("two distinct instance ids both appear as separate live instances" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    flush_redis(host, port);
    RedisInstanceDirectory directory(host, port);

    directory.report_heartbeat("a", "localhost", 9002, 2);
    directory.report_heartbeat("b", "localhost", 9003, 5);

    std::vector<InstanceLoad> instances = directory.live_instances();
    REQUIRE(instances.size() == 2);
    CHECK(load_of(instances, "a")->active_rooms == 2);
    CHECK(load_of(instances, "b")->active_rooms == 5);
}

TEST_CASE("an instance whose heartbeat is gone is excluded even though its load entry remains" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    flush_redis(host, port);
    RedisInstanceDirectory directory(host, port);
    directory.report_heartbeat("a", "localhost", 9002, 2);
    directory.report_heartbeat("b", "localhost", 9003, 5);

    expire_heartbeat(host, port, "a");

    std::vector<InstanceLoad> instances = directory.live_instances();
    REQUIRE(instances.size() == 1);
    CHECK(instances[0].instance_id == "b");
}

TEST_CASE("a heartbeat's host and port round-trip through real Redis" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    flush_redis(host, port);
    RedisInstanceDirectory directory(host, port);

    directory.report_heartbeat("shard-x", "localhost", 9010, 2);

    std::optional<InstanceLoad> load = load_of(directory.live_instances(), "shard-x");
    REQUIRE(load.has_value());
    CHECK(load->host == "localhost");
    CHECK(load->port == 9010);
    CHECK(load->active_rooms == 2);
}

}
