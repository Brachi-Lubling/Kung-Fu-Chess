#pragma once

#include <optional>
#include <string>

// The server's direct reply to one connection's login/register attempt -- transport-
// agnostic, not a broadcast. Mirrors AuthCommand's shape on the way back down the wire.
class AuthReply {
public:
    enum class Kind {
        ok,
        fail
    };

    static AuthReply ok(int account_id, int rating);
    static AuthReply fail(const std::string& reason);

    // Wire encoding: "auth_ok <account_id> <rating>", "auth_fail <reason>".
    std::string to_line() const;

    // Inverse of to_line(); nullopt for anything malformed or unrecognized, same
    // ignore-don't-throw policy as Command::from_line/AuthCommand::from_line.
    static std::optional<AuthReply> from_line(const std::string& line);

    Kind kind() const { return kind_; }

    // Populated for ok; nullopt for fail.
    std::optional<int> account_id() const { return account_id_; }
    std::optional<int> rating() const { return rating_; }

    // Populated for fail; nullopt for ok.
    std::optional<std::string> reason() const { return reason_; }

    bool operator==(const AuthReply& other) const;

private:
    AuthReply(Kind kind, std::optional<int> account_id, std::optional<int> rating, std::optional<std::string> reason);

    Kind kind_;
    std::optional<int> account_id_;
    std::optional<int> rating_;
    std::optional<std::string> reason_;
};
