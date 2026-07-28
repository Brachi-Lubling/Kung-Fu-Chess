#include "ThirdParty/doctest.h"

#include "auth/AuthCommandProcessor.h"

#include "auth/SqliteAccountStore.h"
#include "auth/AuthCommand.h"
#include "auth/AuthReply.h"
#include "Constants.h"

TEST_SUITE("AuthCommandProcessor::apply") {

TEST_CASE("registering a fresh username succeeds") {
    SqliteAccountStore accounts(":memory:");

    const AuthReply reply = AuthCommandProcessor::apply(accounts, AuthCommand::register_account("brachi", "secret"));

    CHECK(reply.kind() == AuthReply::Kind::ok);
    REQUIRE(reply.account_id().has_value());
    CHECK(reply.rating() == constants::kStartingRating);
}

TEST_CASE("registering an already-used username fails") {
    SqliteAccountStore accounts(":memory:");
    AuthCommandProcessor::apply(accounts, AuthCommand::register_account("brachi", "secret"));

    const AuthReply reply = AuthCommandProcessor::apply(accounts, AuthCommand::register_account("brachi", "other"));

    CHECK(reply.kind() == AuthReply::Kind::fail);
    CHECK(reply.reason() == AuthReply::Reason::username_taken);
}

TEST_CASE("logging in with correct credentials succeeds") {
    SqliteAccountStore accounts(":memory:");
    const AuthReply registered =
        AuthCommandProcessor::apply(accounts, AuthCommand::register_account("brachi", "secret"));
    REQUIRE(registered.account_id().has_value());

    const AuthReply reply = AuthCommandProcessor::apply(accounts, AuthCommand::login("brachi", "secret"));

    CHECK(reply.kind() == AuthReply::Kind::ok);
    CHECK(reply.account_id() == registered.account_id());
    CHECK(reply.rating() == constants::kStartingRating);
}

TEST_CASE("logging in with a wrong password fails") {
    SqliteAccountStore accounts(":memory:");
    AuthCommandProcessor::apply(accounts, AuthCommand::register_account("brachi", "secret"));

    const AuthReply reply = AuthCommandProcessor::apply(accounts, AuthCommand::login("brachi", "wrong"));

    CHECK(reply.kind() == AuthReply::Kind::fail);
    CHECK(reply.reason() == AuthReply::Reason::bad_credentials);
}

TEST_CASE("logging in with a username that was never registered fails") {
    SqliteAccountStore accounts(":memory:");

    const AuthReply reply = AuthCommandProcessor::apply(accounts, AuthCommand::login("ghost", "anything"));

    CHECK(reply.kind() == AuthReply::Kind::fail);
    CHECK(reply.reason() == AuthReply::Reason::bad_credentials);
}

}
