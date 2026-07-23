#pragma once

class AccountStore;
class AuthCommand;
class AuthReply;

// Thin adapter from an AuthCommand to an AccountStore call, producing the AuthReply to
// send back -- stateless, mirrors ClientCommand's shape. Has no concept of "already
// logged in"; that's connection-level state only GameServer knows about, so this class
// only ever produces bad_credentials/username_taken/ok.
class AuthCommandProcessor {
public:
    static AuthReply apply(AccountStore& accounts, const AuthCommand& command);
};
