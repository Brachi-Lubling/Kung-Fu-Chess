#include "ThirdParty/doctest.h"

#include "matchmaker/RemoteMatchmaker.h"

#include <cstdlib>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include "Constants.h"
#include "allocator/InMemoryInstanceDirectory.h"
#include "matchmaker/InMemoryMatchmaker.h"
#include "matchmaker/MatchmakingRequestDispatcher.h"
#include "server/RedisRequestServer.h"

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

// Runs a RedisRequestServer dispatching onto a real InMemoryMatchmaker on a background
// thread, via MatchmakingRequestDispatcher -- the exact same class kfc_matchmaker's own
// main.cpp uses. Listens on the same fixed constants::kMatchmakingRequestQueue every
// RemoteMatchmaker instance pushes onto -- same reasoning and same sequential-test-only
// safety as RemoteAccountStoreTests.cpp's AuthWorker.
class MatchWorker {
public:
    MatchWorker(const std::string& host, int port, int capacity_per_instance)
        : instances_(),
          matchmaker_(instances_, capacity_per_instance),
          server_(host, port, constants::kMatchmakingRequestQueue, /*reply_ttl_seconds=*/5),
          thread_([this] {
              server_.run([this](const std::string& payload) {
                  return MatchmakingRequestDispatcher::dispatch(matchmaker_, payload);
              });
          }) {
        instances_.report_heartbeat("local", "localhost", 9002, 0);
    }

    ~MatchWorker() {
        server_.stop();
        thread_.join();
    }

private:
    InMemoryInstanceDirectory instances_;
    InMemoryMatchmaker matchmaker_;
    RedisRequestServer server_;
    std::thread thread_;
};

}

TEST_SUITE("RemoteMatchmaker") {

TEST_CASE("enqueue for the first waiting account returns nullopt" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    MatchWorker worker(host, port, /*capacity_per_instance=*/20);
    RemoteMatchmaker matchmaker(host, port, "rmm-test-a");

    EnqueueOutcome outcome = matchmaker.enqueue(1, 1200);
    CHECK(outcome.own_outcome == std::nullopt);
    CHECK(outcome.paired_account_id == std::nullopt);
}

TEST_CASE("the second compatible enqueue returns the first account's id and its own match immediately" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    MatchWorker worker(host, port, /*capacity_per_instance=*/20);
    RemoteMatchmaker matchmaker(host, port, "rmm-test-b");

    matchmaker.enqueue(1, 1200);
    EnqueueOutcome second = matchmaker.enqueue(2, 1200);

    REQUIRE(second.paired_account_id == 1);
    REQUIRE(second.own_outcome.has_value());
    CHECK_FALSE(second.own_outcome->room_code.empty());
    CHECK(second.own_outcome->instance_id == "local");
}

TEST_CASE("the waiting account's later poll and the completing account's own_outcome resolve the same room and "
          "the same live instance, with opposite colors" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    MatchWorker worker(host, port, /*capacity_per_instance=*/20);
    RemoteMatchmaker matchmaker(host, port, "rmm-test-c");

    matchmaker.enqueue(1, 1200);
    EnqueueOutcome second = matchmaker.enqueue(2, 1200);
    std::optional<MatchedInstance> first = matchmaker.poll(1);

    REQUIRE(first.has_value());
    REQUIRE(second.own_outcome.has_value());
    CHECK(first->room_code == second.own_outcome->room_code);
    CHECK(first->color != second.own_outcome->color);
    CHECK(first->instance_id == "local");
    CHECK(second.own_outcome->instance_id == "local");
    CHECK(first->host == "localhost");
    CHECK(first->port == 9002);
}

TEST_CASE("poll before any match forms returns nullopt" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    MatchWorker worker(host, port, /*capacity_per_instance=*/20);
    RemoteMatchmaker matchmaker(host, port, "rmm-test-d");

    matchmaker.enqueue(1, 1200);

    CHECK(matchmaker.poll(1) == std::nullopt);
}

TEST_CASE("when every live instance is full, poll still resolves room_code/color with no instance placement" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    MatchWorker worker(host, port, /*capacity_per_instance=*/0);
    RemoteMatchmaker matchmaker(host, port, "rmm-test-e");

    matchmaker.enqueue(1, 1200);
    matchmaker.enqueue(2, 1200);

    std::optional<MatchedInstance> outcome = matchmaker.poll(1);

    REQUIRE(outcome.has_value());
    CHECK_FALSE(outcome->room_code.empty());
    CHECK(outcome->instance_id == std::nullopt);
    CHECK(outcome->host == std::nullopt);
    CHECK(outcome->port == std::nullopt);
}

TEST_CASE("cancel returns true for a waiting account and false after" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    MatchWorker worker(host, port, /*capacity_per_instance=*/20);
    RemoteMatchmaker matchmaker(host, port, "rmm-test-f");

    matchmaker.enqueue(1, 1200);

    CHECK(matchmaker.cancel(1) == true);
    CHECK(matchmaker.cancel(1) == false);
}

TEST_CASE("waiting_ms returns the queue's own value" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    MatchWorker worker(host, port, /*capacity_per_instance=*/20);
    RemoteMatchmaker matchmaker(host, port, "rmm-test-g");

    matchmaker.enqueue(1, 1200);

    CHECK(matchmaker.waiting_ms(1) == 0);
}

TEST_CASE("a request with no matchmaker service running fails fast instead of hanging" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    RemoteMatchmaker matchmaker(host, port, "rmm-test-h-nobody-home");

    CHECK_THROWS_AS(matchmaker.enqueue(1, 1200), std::runtime_error);
}

}
