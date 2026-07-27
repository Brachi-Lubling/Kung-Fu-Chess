#include "auth/AuthCommandProcessor.h"

#include <optional>

#include "auth/AccountStore.h"
#include "auth/AuthCommand.h"
#include "auth/AuthReply.h"

AuthReply AuthCommandProcessor::apply(AccountStore& accounts, const AuthCommand& command) {
    switch (command.kind()) {
        case AuthCommand::Kind::login: {
            const std::optional<int> account_id = accounts.authenticate(command.username(), command.password());
            if (!account_id.has_value()) {
                return AuthReply::fail(AuthReply::Reason::bad_credentials);
            }
            return AuthReply::ok(*account_id, accounts.rating(*account_id));
        }
        case AuthCommand::Kind::register_account: {
            const std::optional<int> account_id = accounts.create_account(command.username(), command.password());
            if (!account_id.has_value()) {
                return AuthReply::fail(AuthReply::Reason::username_taken);
            }
            return AuthReply::ok(*account_id, accounts.rating(*account_id));
        }
    }
    return AuthReply::fail(AuthReply::Reason::bad_credentials);
}
