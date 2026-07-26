#pragma once

class AccountStore;
class AuthCommand;
class AuthReply;

class AuthCommandProcessor {
public:
    static AuthReply apply(AccountStore& accounts, const AuthCommand& command);
};
