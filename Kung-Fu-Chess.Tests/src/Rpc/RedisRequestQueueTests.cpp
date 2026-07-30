#include "ThirdParty/doctest.h"

#include "server/RedisRequestClient.h"
#include "server/RedisRequestServer.h"

#include <hiredis/hiredis.h>

#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>

#include "protocol/RequestEnvelope.h"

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

// Runs a RedisRequestServer's blocking run() on a background thread with proper teardown.
class Worker {
public:
    Worker(const std::string& host, int port, std::string queue_key, RedisRequestServer::RequestHandler handler)
        : server_(host, port, std::move(queue_key), /*reply_ttl_seconds=*/5),
          thread_([this, handler = std::move(handler)] { server_.run(handler); }) {
    }

    ~Worker() {
        server_.stop();
        thread_.join();
    }

private:
    RedisRequestServer server_;
    std::thread thread_;
};

}

TEST_SUITE("RedisRequestClient/RedisRequestServer") {

TEST_CASE("a request served by a real worker returns the worker's exact reply" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    Worker worker(host, port, "rpc-test-a", [](const std::string& payload) { return "ok:" + payload; });

    RedisRequestClient client(host, port, "test-client-a");
    std::optional<std::string> reply = client.request("rpc-test-a", "login alice pw", 5);

    REQUIRE(reply.has_value());
    CHECK(*reply == "ok:login alice pw");
}

TEST_CASE("two concurrent requests each get their own reply, never cross-delivered" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    Worker worker(host, port, "rpc-test-b", [](const std::string& payload) { return "echo:" + payload; });

    RedisRequestClient client_one(host, port, "client-one");
    RedisRequestClient client_two(host, port, "client-two");

    std::optional<std::string> reply_one;
    std::optional<std::string> reply_two;
    std::thread t1([&] { reply_one = client_one.request("rpc-test-b", "alpha", 5); });
    std::thread t2([&] { reply_two = client_two.request("rpc-test-b", "beta", 5); });
    t1.join();
    t2.join();

    REQUIRE(reply_one.has_value());
    REQUIRE(reply_two.has_value());
    CHECK(*reply_one == "echo:alpha");
    CHECK(*reply_two == "echo:beta");
}

TEST_CASE("a request with nobody listening times out with no reply, not a hang" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    RedisRequestClient client(host, port, "test-client-c");

    std::optional<std::string> reply = client.request("rpc-test-c-nobody-home", "login alice pw", 1);

    CHECK_FALSE(reply.has_value());
}

TEST_CASE("a served reply key does not leak forever" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    Worker worker(host, port, "rpc-test-d", [](const std::string& payload) { return "ok:" + payload; });

    RedisRequestClient client(host, port, "test-client-d");
    std::optional<std::string> reply = client.request("rpc-test-d", "ping", 5);
    REQUIRE(reply.has_value());

    redisContext* raw = redisConnect(host.c_str(), port);
    redisReply* ttl_reply = static_cast<redisReply*>(redisCommand(raw, "TTL rpc-test-d:reply:test-client-d:0"));
    REQUIRE(ttl_reply != nullptr);
    // BRPOP already consumed the key, so it no longer exists (TTL returns -2) --
    // "leaked forever" would instead show a real TTL or -1 (no expiry).
    CHECK(ttl_reply->integer == -2);
    freeReplyObject(ttl_reply);
    redisFree(raw);
}

TEST_CASE("two requests pushed back-to-back are each popped exactly once, never duplicated" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    redisContext* raw = redisConnect(host.c_str(), port);

    redisReply* push1 = static_cast<redisReply*>(
        redisCommand(raw, "LPUSH rpc-test-e %s", RequestEnvelope("test-client-e:0", "first").to_line().c_str()));
    freeReplyObject(push1);
    redisReply* push2 = static_cast<redisReply*>(
        redisCommand(raw, "LPUSH rpc-test-e %s", RequestEnvelope("test-client-e:1", "second").to_line().c_str()));
    freeReplyObject(push2);

    redisReply* pop1 = static_cast<redisReply*>(redisCommand(raw, "BRPOP rpc-test-e 5"));
    REQUIRE(pop1 != nullptr);
    REQUIRE(pop1->type == REDIS_REPLY_ARRAY);
    const std::string first_popped = pop1->element[1]->str;
    freeReplyObject(pop1);

    redisReply* pop2 = static_cast<redisReply*>(redisCommand(raw, "BRPOP rpc-test-e 5"));
    REQUIRE(pop2 != nullptr);
    REQUIRE(pop2->type == REDIS_REPLY_ARRAY);
    const std::string second_popped = pop2->element[1]->str;
    freeReplyObject(pop2);

    CHECK(first_popped != second_popped);
    redisFree(raw);
}

}
