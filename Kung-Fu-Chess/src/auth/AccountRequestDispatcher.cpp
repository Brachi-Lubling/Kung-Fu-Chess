#include "auth/AccountRequestDispatcher.h"

#include <optional>
#include <stdexcept>

#include "auth/AccountQuery.h"
#include "auth/AccountQueryReply.h"
#include "auth/AccountStore.h"
#include "auth/AuthCommand.h"
#include "auth/AuthCommandProcessor.h"
#include "auth/AuthReply.h"

namespace {

std::string dispatch_query(AccountStore& accounts, const AccountQuery& query) {
    try {
        switch (query.kind()) {
            case AccountQuery::Kind::rating:
                return AccountQueryReply::ok(accounts.rating(query.account_id())).to_line();
            case AccountQuery::Kind::apply_rating_delta:
                return AccountQueryReply::ok(accounts.apply_rating_delta(query.account_id(), *query.delta()))
                    .to_line();
        }
    } catch (const std::out_of_range&) {
        return AccountQueryReply::not_found().to_line();
    } catch (const std::exception& e) {
        return AccountQueryReply::error(e.what()).to_line();
    }
    return AccountQueryReply::error("unreachable").to_line();
}

}

std::string AccountRequestDispatcher::dispatch(AccountStore& accounts, const std::string& payload) {
    if (std::optional<AuthCommand> cmd = AuthCommand::from_line(payload)) {
        return AuthCommandProcessor::apply(accounts, *cmd).to_line();
    }

    if (std::optional<AccountQuery> query = AccountQuery::from_line(payload)) {
        return dispatch_query(accounts, *query);
    }

    return AccountQueryReply::error("unrecognized request").to_line();
}
