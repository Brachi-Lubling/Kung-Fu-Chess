#pragma once

#include <optional>
#include <string>

class AuthReply {
public:
    enum class Kind {
        ok,
        fail
    };

    // A reason a peer sent that this build does not know maps to `unknown`, so a newer
    // server can add reasons without an older client silently dropping the reply.
    enum class Reason {
        bad_credentials,
        username_taken,
        already_logged_in,
        unknown
    };

    static AuthReply ok(int account_id, int rating);
    static AuthReply fail(Reason reason);

    std::string to_line() const;

    static std::optional<AuthReply> from_line(const std::string& line);

    Kind kind() const { return kind_; }

    std::optional<int> account_id() const { return account_id_; }
    std::optional<int> rating() const { return rating_; }

    std::optional<Reason> reason() const { return reason_; }

    bool operator==(const AuthReply& other) const;

private:
    AuthReply(Kind kind, std::optional<int> account_id, std::optional<int> rating, std::optional<Reason> reason);

    Kind kind_;
    std::optional<int> account_id_;
    std::optional<int> rating_;
    std::optional<Reason> reason_;
};
