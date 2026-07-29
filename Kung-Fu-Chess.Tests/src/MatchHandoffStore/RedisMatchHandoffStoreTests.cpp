#include "ThirdParty/doctest.h"

#include "lobby/RedisMatchHandoffStore.h"

#include <hiredis/hiredis.h>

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

}

TEST_SUITE("RedisMatchHandoffStore") {

TEST_CASE("a store with nothing put yet has no pending match for any room code" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    flush_redis(host, port);
    RedisMatchHandoffStore store(host, port);

    CHECK_FALSE(store.find("ROOM1").has_value());
}

TEST_CASE("a stored pending match round-trips through real Redis" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    flush_redis(host, port);
    RedisMatchHandoffStore store(host, port);

    store.put(MatchHandoff{ "ROOM1", 1, 2 });

    std::optional<MatchHandoff> match = store.find("ROOM1");
    REQUIRE(match.has_value());
    CHECK(match->room_code == "ROOM1");
    CHECK(match->white_account_id == 1);
    CHECK(match->black_account_id == 2);
}

TEST_CASE("putting a second match under the same room code overwrites the first" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    flush_redis(host, port);
    RedisMatchHandoffStore store(host, port);
    store.put(MatchHandoff{ "ROOM1", 1, 2 });

    store.put(MatchHandoff{ "ROOM1", 3, 4 });

    std::optional<MatchHandoff> match = store.find("ROOM1");
    REQUIRE(match.has_value());
    CHECK(match->white_account_id == 3);
    CHECK(match->black_account_id == 4);
}

TEST_CASE("remove deletes the record so a subsequent find sees nothing" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    flush_redis(host, port);
    RedisMatchHandoffStore store(host, port);
    store.put(MatchHandoff{ "ROOM1", 1, 2 });

    store.remove("ROOM1");

    CHECK_FALSE(store.find("ROOM1").has_value());
}

}
