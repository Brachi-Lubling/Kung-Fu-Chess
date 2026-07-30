#include "ThirdParty/doctest.h"

#include "auth/AccountRequestDispatcher.h"

#include "auth/AccountQuery.h"
#include "auth/AccountQueryReply.h"
#include "auth/AuthCommand.h"
#include "auth/AuthReply.h"
#include "auth/InMemoryAccountStore.h"

TEST_SUITE("AccountRequestDispatcher") {

TEST_CASE("an AuthCommand line registers an account and replies with auth_ok") {
    InMemoryAccountStore accounts;

    std::string reply_line = AccountRequestDispatcher::dispatch(accounts, AuthCommand::register_account("brachi", "pw1").to_line());

    std::optional<AuthReply> reply = AuthReply::from_line(reply_line);
    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::ok);
    CHECK(reply->rating() == 1200);
}

TEST_CASE("a duplicate registration replies with auth_fail username_taken") {
    InMemoryAccountStore accounts;
    AccountRequestDispatcher::dispatch(accounts, AuthCommand::register_account("brachi", "pw1").to_line());

    std::string reply_line = AccountRequestDispatcher::dispatch(accounts, AuthCommand::register_account("brachi", "pw2").to_line());

    std::optional<AuthReply> reply = AuthReply::from_line(reply_line);
    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AuthReply::Kind::fail);
    CHECK(reply->reason() == AuthReply::Reason::username_taken);
}

TEST_CASE("an account_rating query for a known account replies ok with its rating") {
    InMemoryAccountStore accounts;
    std::optional<int> account_id = accounts.create_account("brachi", "pw1");
    REQUIRE(account_id.has_value());

    std::string reply_line = AccountRequestDispatcher::dispatch(accounts, AccountQuery::rating(*account_id).to_line());

    CHECK(AccountQueryReply::from_line(reply_line) == AccountQueryReply::ok(1200));
}

TEST_CASE("an account_rating query for an unknown account replies not_found, not a thrown error") {
    InMemoryAccountStore accounts;

    std::string reply_line = AccountRequestDispatcher::dispatch(accounts, AccountQuery::rating(999).to_line());

    CHECK(AccountQueryReply::from_line(reply_line) == AccountQueryReply::not_found());
}

TEST_CASE("an account_apply_rating_delta query updates and replies with the new rating") {
    InMemoryAccountStore accounts;
    std::optional<int> account_id = accounts.create_account("brachi", "pw1");
    REQUIRE(account_id.has_value());

    std::string reply_line =
        AccountRequestDispatcher::dispatch(accounts, AccountQuery::apply_rating_delta(*account_id, 16).to_line());

    CHECK(AccountQueryReply::from_line(reply_line) == AccountQueryReply::ok(1216));
}

TEST_CASE("an account_apply_rating_delta query for an unknown account replies not_found") {
    InMemoryAccountStore accounts;

    std::string reply_line = AccountRequestDispatcher::dispatch(accounts, AccountQuery::apply_rating_delta(999, 16).to_line());

    CHECK(AccountQueryReply::from_line(reply_line) == AccountQueryReply::not_found());
}

TEST_CASE("a line that is neither an AuthCommand nor an AccountQuery replies with an error, not a crash") {
    InMemoryAccountStore accounts;

    std::string reply_line = AccountRequestDispatcher::dispatch(accounts, "garbage line");

    std::optional<AccountQueryReply> reply = AccountQueryReply::from_line(reply_line);
    REQUIRE(reply.has_value());
    CHECK(reply->kind() == AccountQueryReply::Kind::error);
}

}
