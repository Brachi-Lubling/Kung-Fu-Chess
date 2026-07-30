#pragma once

#include <optional>
#include <string>

// The Shard -> Auth-service leg of AccountStore's rating methods, carried as the payload
// of a RedisRequestClient/RedisRequestServer RPC call. Login/register stay on
// AuthCommand/AuthReply (the client-facing shape, unchanged) -- this is a second, smaller
// pair covering AccountStore's other two methods, so RemoteAccountStore has a wire format
// for all four AccountStore methods, not just login/register.
class AccountQuery {
public:
    enum class Kind {
        rating,
        apply_rating_delta
    };

    static AccountQuery rating(int account_id);
    static AccountQuery apply_rating_delta(int account_id, int delta);

    std::string to_line() const;

    static std::optional<AccountQuery> from_line(const std::string& line);

    Kind kind() const { return kind_; }
    int account_id() const { return account_id_; }

    // Only meaningful for Kind::apply_rating_delta.
    std::optional<int> delta() const { return delta_; }

    bool operator==(const AccountQuery& other) const;

private:
    AccountQuery(Kind kind, int account_id, std::optional<int> delta);

    Kind kind_;
    int account_id_;
    std::optional<int> delta_;
};
