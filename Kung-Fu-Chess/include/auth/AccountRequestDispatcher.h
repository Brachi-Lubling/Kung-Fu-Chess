#pragma once

#include <string>

class AccountStore;

// kfc_auth's request handler: decodes one RPC payload as either an AuthCommand
// (login/register, delegating to AuthCommandProcessor::apply exactly as a Shard's own
// in-process handling already did) or an AccountQuery (rating/apply_rating_delta), and
// encodes the AccountStore call's outcome back onto the wire. The one place this mapping
// lives, so kfc_auth's main.cpp and any test exercising the same dispatch logic can't
// drift apart.
class AccountRequestDispatcher {
public:
    static std::string dispatch(AccountStore& accounts, const std::string& payload);
};
