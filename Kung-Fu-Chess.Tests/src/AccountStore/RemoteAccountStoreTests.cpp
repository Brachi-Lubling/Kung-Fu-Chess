#include "ThirdParty/doctest.h"

#include "auth/RemoteAccountStore.h"

#include <cstdlib>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include "Constants.h"
#include "auth/AccountQuery.h"
#include "auth/AccountStore.h"
#include "auth/AuthCommand.h"
#include "auth/AuthCommandProcessor.h"
#include "auth/InMemoryAccountStore.h"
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

// Dispatches one RPC request against a real AccountStore -- the exact same dispatch
// logic kfc_auth's own request handler uses, kept in lockstep by living right next to
// the test that exercises RemoteAccountStore's client side against it.
std::string handle_account_request(AccountStore& accounts, const std::string& payload) {
    if (std::optional<AuthCommand> cmd = AuthCommand::from_line(payload)) {
        return AuthCommandProcessor::apply(accounts, *cmd).to_line();
    }

    if (std::optional<AccountQuery> query = AccountQuery::from_line(payload)) {
        try {
            switch (query->kind()) {
                case AccountQuery::Kind::rating:
                    return AccountQueryReply::ok(accounts.rating(query->account_id())).to_line();
                case AccountQuery::Kind::apply_rating_delta:
                    return AccountQueryReply::ok(accounts.apply_rating_delta(query->account_id(), *query->delta()))
                        .to_line();
            }
        } catch (const std::out_of_range&) {
            return AccountQueryReply::not_found().to_line();
        } catch (const std::exception& e) {
            return AccountQueryReply::error(e.what()).to_line();
        }
    }

    return AccountQueryReply::error("unrecognized request").to_line();
}

// Runs a RedisRequestServer dispatching onto a real AccountStore on a background thread.
// Listens on the same fixed constants::kAuthRequestQueue every RemoteAccountStore instance
// pushes onto -- that queue name is a real constant, not test-configurable, so unlike
// RedisRequestQueueTests.cpp's tests, these can't use a per-test queue key to isolate
// themselves. Safe because doctest runs test cases sequentially and each AuthWorker is
// fully stopped (destructor joins its thread) before the next test's worker starts.
class AuthWorker {
public:
    AuthWorker(const std::string& host, int port)
        : server_(host, port, constants::kAuthRequestQueue, /*reply_ttl_seconds=*/5),
          thread_([this] { server_.run([this](const std::string& payload) { return handle_account_request(accounts_, payload); }); }) {
    }

    ~AuthWorker() {
        server_.stop();
        thread_.join();
    }

private:
    InMemoryAccountStore accounts_;
    RedisRequestServer server_;
    std::thread thread_;
};

}

TEST_SUITE("RemoteAccountStore") {

TEST_CASE("registering then logging in returns the same account id" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    AuthWorker worker(host, port);
    RemoteAccountStore store(host, port, "rpc-account-test-a");

    std::optional<int> created = store.create_account("brachi", "pw1");
    REQUIRE(created.has_value());

    std::optional<int> logged_in = store.authenticate("brachi", "pw1");
    REQUIRE(logged_in.has_value());
    CHECK(*logged_in == *created);
}

TEST_CASE("authenticate with the wrong password fails" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    AuthWorker worker(host, port);
    RemoteAccountStore store(host, port, "rpc-account-test-b");

    store.create_account("brachi", "pw1");

    CHECK_FALSE(store.authenticate("brachi", "wrong").has_value());
}

TEST_CASE("create_account rejects a duplicate username" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    AuthWorker worker(host, port);
    RemoteAccountStore store(host, port, "rpc-account-test-c");

    REQUIRE(store.create_account("brachi", "pw1").has_value());
    CHECK_FALSE(store.create_account("brachi", "pw2").has_value());
}

TEST_CASE("rating starts at the default and reflects apply_rating_delta" * doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    AuthWorker worker(host, port);
    RemoteAccountStore store(host, port, "rpc-account-test-d");

    std::optional<int> account_id = store.create_account("brachi", "pw1");
    REQUIRE(account_id.has_value());

    CHECK(store.rating(*account_id) == 1200);
    CHECK(store.apply_rating_delta(*account_id, 16) == 1216);
    CHECK(store.rating(*account_id) == 1216);
}

TEST_CASE("rating on an unknown account id throws out_of_range, not a silent default" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    AuthWorker worker(host, port);
    RemoteAccountStore store(host, port, "rpc-account-test-e");

    CHECK_THROWS_AS(store.rating(999), std::out_of_range);
    CHECK_THROWS_AS(store.apply_rating_delta(999, 16), std::out_of_range);
}

TEST_CASE("a request with no auth service running fails fast instead of hanging" *
          doctest::skip(kSkipIfNoLiveRedis)) {
    const auto [host, port] = *test_host_port();
    RemoteAccountStore store(host, port, "rpc-account-test-f-nobody-home");

    CHECK_THROWS_AS(store.create_account("brachi", "pw1"), std::runtime_error);
}

}
