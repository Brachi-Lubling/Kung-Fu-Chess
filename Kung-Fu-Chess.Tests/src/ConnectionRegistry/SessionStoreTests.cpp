#include "ThirdParty/doctest.h"

#include <optional>

#include "server/SessionStore.h"

TEST_SUITE("SessionStore::open/close") {

TEST_CASE("a freshly opened connection's session is empty") {
    SessionStore store;
    store.open(1);

    std::optional<Session> session = store.find(1);

    REQUIRE(session.has_value());
    CHECK(session->room_id == std::nullopt);
    CHECK(session->account_id == std::nullopt);
}

TEST_CASE("closing a roomless connection reports no room_id") {
    SessionStore store;
    store.open(1);

    std::optional<Session> closed = store.close(1);

    REQUIRE(closed.has_value());
    CHECK(closed->room_id == std::nullopt);
}

TEST_CASE("closing a connection with a room assigned reports that room_id") {
    SessionStore store;
    store.open(1);
    store.set_room_id(1, "R1");

    std::optional<Session> closed = store.close(1);

    REQUIRE(closed.has_value());
    CHECK(closed->room_id == "R1");
}

TEST_CASE("closing a never-opened id is a safe no-op") {
    SessionStore store;

    CHECK(store.close(1) == std::nullopt);
}

TEST_CASE("closing an already-closed connection again returns nullopt") {
    SessionStore store;
    store.open(1);
    store.close(1);

    CHECK(store.close(1) == std::nullopt);
}

TEST_CASE("find after close returns nullopt") {
    SessionStore store;
    store.open(1);

    store.close(1);

    CHECK(store.find(1) == std::nullopt);
}

}

TEST_SUITE("SessionStore::session mutation") {

TEST_CASE("set_account_id is reflected in find") {
    SessionStore store;
    store.open(1);

    store.set_account_id(1, 42);

    CHECK(store.find(1)->account_id == 42);
}

TEST_CASE("set_room_id is reflected in find") {
    SessionStore store;
    store.open(1);

    store.set_room_id(1, "R1");

    CHECK(store.find(1)->room_id == "R1");
}

TEST_CASE("set_account_id on a never-opened id is a safe no-op") {
    SessionStore store;

    store.set_account_id(1, 42);

    CHECK(store.find(1) == std::nullopt);
}

TEST_CASE("set_room_id on a never-opened id is a safe no-op") {
    SessionStore store;

    store.set_room_id(1, "R1");

    CHECK(store.find(1) == std::nullopt);
}

}

TEST_SUITE("SessionStore::id_for_account") {

TEST_CASE("id_for_account finds the open connection with a matching account_id") {
    SessionStore store;
    store.open(1);
    store.set_account_id(1, 42);

    CHECK(store.id_for_account(42) == 1);
}

TEST_CASE("id_for_account returns nullopt when no connection matches") {
    SessionStore store;
    store.open(1);
    store.set_account_id(1, 42);

    CHECK(store.id_for_account(99) == std::nullopt);
}

TEST_CASE("id_for_account returns nullopt after that connection closes") {
    SessionStore store;
    store.open(1);
    store.set_account_id(1, 42);
    store.close(1);

    CHECK(store.id_for_account(42) == std::nullopt);
}

TEST_CASE("id_for_account distinguishes among multiple live entries") {
    SessionStore store;
    store.open(1);
    store.open(2);

    store.set_account_id(1, 100);
    store.set_account_id(2, 200);

    CHECK(store.id_for_account(100) == 1);
    CHECK(store.id_for_account(200) == 2);
}

TEST_CASE("closing a connection that never set an account_id is a safe no-op") {
    SessionStore store;
    store.open(1);

    store.close(1);

    CHECK(store.id_for_account(1) == std::nullopt);
}

TEST_CASE("set_account_id with a duplicate account_id, last write wins") {
    SessionStore store;
    store.open(1);
    store.open(2);

    store.set_account_id(1, 100);
    store.set_account_id(2, 100);

    CHECK(store.id_for_account(100) == 2);
}

TEST_CASE("closing the older of two same-account connections doesn't clobber the newer one's mapping") {
    SessionStore store;
    store.open(1);
    store.open(2);
    store.set_account_id(1, 100);
    store.set_account_id(2, 100);

    store.close(1);

    CHECK(store.id_for_account(100) == 2);
}

TEST_CASE("closing both same-account connections in order leaves no mapping behind") {
    SessionStore store;
    store.open(1);
    store.open(2);
    store.set_account_id(1, 100);
    store.set_account_id(2, 100);

    store.close(1);
    store.close(2);

    CHECK(store.id_for_account(100) == std::nullopt);
}

TEST_CASE("closing the newer of two same-account connections first, then the older, leaves no mapping behind") {
    SessionStore store;
    store.open(1);
    store.open(2);
    store.set_account_id(1, 100);
    store.set_account_id(2, 100);

    store.close(2);
    CHECK(store.id_for_account(100) == std::nullopt);

    store.close(1);
    CHECK(store.id_for_account(100) == std::nullopt);
}

TEST_CASE("re-authenticating a connection to a new account_id retires the old account_id's mapping") {
    SessionStore store;
    store.open(1);

    store.set_account_id(1, 100);
    store.set_account_id(1, 200);

    CHECK(store.id_for_account(100) == std::nullopt);
    CHECK(store.id_for_account(200) == 1);
}

}
