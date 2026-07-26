#pragma once

#include <optional>
#include <string>

class AuthReply {
public:
    enum class Kind {
        ok,
        fail
    };

    static AuthReply ok(int account_id, int rating);
    static AuthReply fail(const std::string& reason);

    std::string to_line() const;

    static std::optional<AuthReply> from_line(const std::string& line);

    Kind kind() const { return kind_; }

    std::optional<int> account_id() const { return account_id_; }
    std::optional<int> rating() const { return rating_; }

    std::optional<std::string> reason() const { return reason_; }

    bool operator==(const AuthReply& other) const;

private:
    AuthReply(Kind kind, std::optional<int> account_id, std::optional<int> rating, std::optional<std::string> reason);

    Kind kind_;
    std::optional<int> account_id_;
    std::optional<int> rating_;
    std::optional<std::string> reason_;
};
