#pragma once

#include <optional>
#include <string>

// A typed, transport-agnostic login/register intent: the shared vocabulary between a
// client and the account layer. Usernames/passwords may not contain whitespace -- the
// wire format is space-delimited with no quoting, same limitation Command's own wire
// format has. A password containing a space is simply unparseable; this is an accepted,
// documented constraint for now.
class AuthCommand {
public:
    enum class Kind {
        login,
        register_account // named to avoid the reserved word `register`
    };

    static AuthCommand login(const std::string& username, const std::string& password);
    static AuthCommand register_account(const std::string& username, const std::string& password);

    // Wire encoding: "login <username> <password>", "register <username> <password>".
    std::string to_line() const;

    // Inverse of to_line(); nullopt for anything malformed or unrecognized, same
    // ignore-don't-throw policy as Command::from_line.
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
