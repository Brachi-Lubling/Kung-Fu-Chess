#include "ThirdParty/doctest.h"

#include "auth/AuthCommand.h"

TEST_SUITE("AuthCommand") {

TEST_CASE("login carries its username and password") {
    AuthCommand cmd = AuthCommand::login("brachi", "pw1");

    CHECK(cmd.kind() == AuthCommand::Kind::login);
    CHECK(cmd.username() == "brachi");
    CHECK(cmd.password() == "pw1");
}

TEST_CASE("register_account carries its username and password") {
    AuthCommand cmd = AuthCommand::register_account("brachi", "pw1");

    CHECK(cmd.kind() == AuthCommand::Kind::register_account);
    CHECK(cmd.username() == "brachi");
    CHECK(cmd.password() == "pw1");
}

TEST_CASE("commands of the same kind, username and password are equal") {
    CHECK(AuthCommand::login("brachi", "pw1") == AuthCommand::login("brachi", "pw1"));
}

TEST_CASE("commands differing in kind are not equal") {
    CHECK_FALSE(AuthCommand::login("brachi", "pw1") == AuthCommand::register_account("brachi", "pw1"));
}

TEST_CASE("commands differing in username are not equal") {
    CHECK_FALSE(AuthCommand::login("brachi", "pw1") == AuthCommand::login("other", "pw1"));
}

TEST_CASE("commands differing in password are not equal") {
    CHECK_FALSE(AuthCommand::login("brachi", "pw1") == AuthCommand::login("brachi", "pw2"));
}

// ---- wire encoding ----------------------------------------------------------

TEST_CASE("to_line encodes login/register") {
    CHECK(AuthCommand::login("brachi", "pw1").to_line() == "login brachi pw1");
    CHECK(AuthCommand::register_account("brachi", "pw1").to_line() == "register brachi pw1");
}

TEST_CASE("from_line is the inverse of to_line for every kind") {
    CHECK(AuthCommand::from_line("login brachi pw1") == AuthCommand::login("brachi", "pw1"));
    CHECK(AuthCommand::from_line("register brachi pw1") == AuthCommand::register_account("brachi", "pw1"));
}

TEST_CASE("from_line rejects malformed or unknown input without throwing") {
    SUBCASE("missing argument") {
        CHECK_FALSE(AuthCommand::from_line("login brachi").has_value());
    }
    SUBCASE("extra token") {
        CHECK_FALSE(AuthCommand::from_line("login brachi pw1 extra").has_value());
    }
    SUBCASE("unknown command") {
        CHECK_FALSE(AuthCommand::from_line("foo brachi pw1").has_value());
    }
    SUBCASE("blank line") {
        CHECK_FALSE(AuthCommand::from_line("").has_value());
    }
}

}
