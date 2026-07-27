#include "auth/AuthCommand.h"

#include "protocol/ProtocolTokens.h"
#include "protocol/TokenUtils.h"

AuthCommand::AuthCommand(Kind kind, std::string username, std::string password)
    : kind_(kind), username_(std::move(username)), password_(std::move(password)) {
}

AuthCommand AuthCommand::login(const std::string& username, const std::string& password) {
    return AuthCommand(Kind::login, username, password);
}

AuthCommand AuthCommand::register_account(const std::string& username, const std::string& password) {
    return AuthCommand(Kind::register_account, username, password);
}

std::string AuthCommand::to_line() const {
    const std::string credentials = " " + username_ + " " + password_;
    switch (kind_) {
        case Kind::register_account:
            return protocol_tokens::kRegister + credentials;
        case Kind::login:
            break;
    }
    return protocol_tokens::kLogin + credentials;
}

std::optional<AuthCommand> AuthCommand::from_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return std::nullopt;
    }

    if (tokens[0] == protocol_tokens::kLogin && tokens.size() == 3) {
        return AuthCommand::login(tokens[1], tokens[2]);
    }

    if (tokens[0] == protocol_tokens::kRegister && tokens.size() == 3) {
        return AuthCommand::register_account(tokens[1], tokens[2]);
    }

    return std::nullopt;
}

bool AuthCommand::operator==(const AuthCommand& other) const {
    return kind_ == other.kind_ && username_ == other.username_ && password_ == other.password_;
}
