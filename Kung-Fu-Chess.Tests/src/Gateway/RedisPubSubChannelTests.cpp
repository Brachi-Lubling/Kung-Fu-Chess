#include "ThirdParty/doctest.h"

#include "server/RedisPubSubChannel.h"

#include <hiredis/hiredis.h>

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "server/ShardChannelNames.h"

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

void publish_raw(const std::string& host, int port, const std::string& channel, const std::string& payload) {
    redisContext* ctx = redisConnect(host.c_str(), port);
    redisReply* reply = static_cast<redisReply*>(redisCommand(ctx, "PUBLISH %s %s", channel.c_str(), payload.c_str()));
    freeReplyObject(reply);
    redisFree(ctx);
}

struct ReceivedEnvelope {
    ConnectionId connection_id;
    std::string line;
};

// Runs a RedisPubSubChannel's blocking run() on a background thread and lets a test
// thread wait for the handler to observe an envelope, with proper teardown either way.
class Subscriber {
public:
    Subscriber(const std::string& host, int port, std::string subscribe_channel, std::string publish_channel)
        : channel_(host, port, std::move(subscribe_channel), std::move(publish_channel)), thread_([this] {
              channel_.run([this](ConnectionId id, const std::string& line) {
                  std::lock_guard<std::mutex> lock(mutex_);
                  received_.push_back({ id, line });
                  cv_.notify_all();
              });
          }) {
    }

    ~Subscriber() {
        channel_.stop();
        thread_.join();
    }

    std::optional<ReceivedEnvelope> wait_for_one() {
        std::unique_lock<std::mutex> lock(mutex_);
        const bool arrived = cv_.wait_for(lock, std::chrono::seconds(2), [this] { return !received_.empty(); });
        if (!arrived) {
            return std::nullopt;
        }
        return received_.front();
    }

private:
    RedisPubSubChannel channel_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<ReceivedEnvelope> received_;
    std::thread thread_;
};

}

TEST_SUITE("RedisPubSubChannel") {

TEST_CASE("run() dispatches an envelope published on the subscribe channel" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    Subscriber subscriber(host, port, shard_channel_names::cmd("chan-test-a"), shard_channel_names::reply("chan-test-a"));

    publish_raw(host, port, shard_channel_names::cmd("chan-test-a"), "5 click 3 4");

    std::optional<ReceivedEnvelope> received = subscriber.wait_for_one();
    REQUIRE(received.has_value());
    CHECK(received->connection_id == 5);
    CHECK(received->line == "click 3 4");
}

TEST_CASE("a different channel's traffic is not delivered to this subscriber" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    Subscriber subscriber(host, port, shard_channel_names::cmd("chan-test-b"), shard_channel_names::reply("chan-test-b"));

    publish_raw(host, port, shard_channel_names::cmd("some-other-instance"), "5 click 3 4");
    publish_raw(host, port, shard_channel_names::cmd("chan-test-b"), "9 play");

    std::optional<ReceivedEnvelope> received = subscriber.wait_for_one();
    REQUIRE(received.has_value());
    CHECK(received->connection_id == 9);
    CHECK(received->line == "play");
}

TEST_CASE("publish sends an envelope onto the publish channel" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    RedisPubSubChannel channel(host, port, shard_channel_names::cmd("chan-test-c"),
                                shard_channel_names::reply("chan-test-c"));

    redisContext* raw = redisConnect(host.c_str(), port);
    redisReply* sub_reply =
        static_cast<redisReply*>(redisCommand(raw, "SUBSCRIBE %s", shard_channel_names::reply("chan-test-c").c_str()));
    freeReplyObject(sub_reply);

    channel.publish(7, "lobby_matched R1 w");

    redisReply* message = nullptr;
    redisGetReply(raw, reinterpret_cast<void**>(&message));
    REQUIRE(message != nullptr);
    REQUIRE(message->type == REDIS_REPLY_ARRAY);
    REQUIRE(message->elements == 3);
    CHECK(std::string(message->element[2]->str) == "7 lobby_matched R1 w");
    freeReplyObject(message);
    redisFree(raw);
}

TEST_CASE("the same pair of channel names works with subscribe/publish swapped, mirroring the Gateway's use" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    // Shard side: subscribes to cmd, publishes to reply.
    Subscriber shard_side(host, port, shard_channel_names::cmd("chan-test-e"), shard_channel_names::reply("chan-test-e"));
    // Gateway side: the exact inverse -- subscribes to reply, publishes to cmd.
    RedisPubSubChannel gateway_side(host, port, shard_channel_names::reply("chan-test-e"),
                                     shard_channel_names::cmd("chan-test-e"));

    gateway_side.publish(3, "play");

    std::optional<ReceivedEnvelope> received = shard_side.wait_for_one();
    REQUIRE(received.has_value());
    CHECK(received->connection_id == 3);
    CHECK(received->line == "play");
}

TEST_CASE("stop unblocks a concurrent run() even with nothing published" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    RedisPubSubChannel channel(host, port, shard_channel_names::cmd("chan-test-d"),
                                shard_channel_names::reply("chan-test-d"));

    std::thread runner([&channel] { channel.run([](ConnectionId, const std::string&) {}); });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    channel.stop();
    runner.join();  // would hang forever if stop() didn't unblock the blocking read
}

}
