#pragma once

#include <optional>
#include <string>

// Paired with AccountQuery. `error` carries the real failure message purely for logging
// on the calling Shard -- it is never shown to a player. RemoteAccountStore rethrows it as
// a std::runtime_error, the same failure mode SqliteAccountStore/PostgresAccountStore
// already use for a real SQL failure (as opposed to `not_found`, which mirrors their
// existing std::out_of_range for an unknown account id).
class AccountQueryReply {
public:
    enum class Kind {
        ok,
        not_found,
        error
    };

    static AccountQueryReply ok(int rating);
    static AccountQueryReply not_found();
    static AccountQueryReply error(const std::string& message);

    std::string to_line() const;

    // Unlike AccountQuery, this does not tokenize -- `error`'s message may itself contain
    // spaces, so only the first token (the kind) is split off.
    static std::optional<AccountQueryReply> from_line(const std::string& line);

    Kind kind() const { return kind_; }
    std::optional<int> rating() const { return rating_; }
    std::optional<std::string> message() const { return message_; }

    bool operator==(const AccountQueryReply& other) const;

private:
    AccountQueryReply(Kind kind, std::optional<int> rating, std::optional<std::string> message);

    Kind kind_;
    std::optional<int> rating_;
    std::optional<std::string> message_;
};
