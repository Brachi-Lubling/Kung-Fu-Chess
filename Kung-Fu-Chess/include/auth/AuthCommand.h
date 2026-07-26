#pragma once

#include <optional>
#include <string>

class AuthCommand {
public:
    enum class Kind {
        login,
        register_account
    };

    static AuthCommand login(const std::string& username, const std::string& password);
    static AuthCommand register_account(const std::string& username, const std::string& password);

    std::string to_line() const;

    static std::optional<AuthCommand> from_line(const std::string& line);

    Kind kind() const { return kind_; }
    const std::string& username() const { return username_; }
    const std::string& password() const { return password_; }

    bool operator==(const AuthCommand& other) const;

private:
    AuthCommand(Kind kind, std::string username, std::string password);

    Kind kind_;
    std::string username_;
    std::string password_;
};
