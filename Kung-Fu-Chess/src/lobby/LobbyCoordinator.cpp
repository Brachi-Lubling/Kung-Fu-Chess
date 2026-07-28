#include "lobby/LobbyCoordinator.h"

#include <algorithm>

#include "Constants.h"
#include "lobby/LobbyCommand.h"
#include "lobby/LobbyReply.h"

LobbyCoordinator::LobbyCoordinator(RoomRegistry& rooms, ConnectionRegistry& connections, AccountStore& accounts,
                                    SendFn send)
    : rooms_(rooms), connections_(connections), accounts_(accounts), send_(std::move(send)) {
}

bool LobbyCoordinator::try_handle(websocketpp::connection_hdl hdl, int account_id, const std::string& line) {
    std::optional<LobbyCommand> lobby_command = LobbyCommand::from_line(line);
    if (!lobby_command) {
        return false;
    }
    switch (lobby_command->kind()) {
        case LobbyCommand::Kind::play:
            handle_play(hdl, account_id);
            break;
        case LobbyCommand::Kind::watch:
            handle_watch(hdl, account_id, *lobby_command->room_code());
            break;
    }
    return true;
}

void LobbyCoordinator::tick(int milliseconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    matchmaking_.tick(milliseconds);
    for (auto it = waiting_account_ids_.begin(); it != waiting_account_ids_.end();) {
        const int account_id = *it;
        std::optional<long long> waiting_ms = matchmaking_.waiting_ms(account_id);
        if (waiting_ms && *waiting_ms >= constants::kMatchmakingTimeoutSeconds * 1000LL) {
            matchmaking_.cancel(account_id);
            std::optional<websocketpp::connection_hdl> waiting_hdl = connections_.hdl_for_account(account_id);
            if (waiting_hdl) {
                send_(*waiting_hdl, LobbyReply::timeout().to_line());
            }
            it = waiting_account_ids_.erase(it);
        } else {
            ++it;
        }
    }
}

void LobbyCoordinator::handle_play(websocketpp::connection_hdl hdl, int account_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    const int rating = accounts_.rating(account_id);
    std::optional<int> matched_account_id = matchmaking_.enqueue(account_id, rating);
    std::optional<Match> match = matchmaking_.poll(account_id);
    if (!match) {
        if (std::find(waiting_account_ids_.begin(), waiting_account_ids_.end(), account_id) ==
            waiting_account_ids_.end()) {
            waiting_account_ids_.push_back(account_id);
        }
        send_(hdl, LobbyReply::searching().to_line());
        return;
    }

    GameRoom& room = rooms_.get_or_create(match->room_code);
    connections_.set_room_id(hdl, match->room_code);
    room.add_member(connections_.find(hdl)->id, match->color, account_id);
    send_(hdl, LobbyReply::matched(match->room_code, match->color).to_line());

    if (!matched_account_id) {
        return;
    }
    waiting_account_ids_.erase(
        std::remove(waiting_account_ids_.begin(), waiting_account_ids_.end(), *matched_account_id),
        waiting_account_ids_.end());
    std::optional<Match> other_match = matchmaking_.poll(*matched_account_id);
    if (!other_match) {
        return;
    }
    std::optional<websocketpp::connection_hdl> other_hdl = connections_.hdl_for_account(*matched_account_id);
    if (other_hdl) {
        connections_.set_room_id(*other_hdl, other_match->room_code);
        room.add_member(connections_.find(*other_hdl)->id, other_match->color, *matched_account_id);
        send_(*other_hdl, LobbyReply::matched(other_match->room_code, other_match->color).to_line());
    }
}

void LobbyCoordinator::handle_watch(websocketpp::connection_hdl hdl, int account_id, const std::string& room_code) {
    GameRoom* room = rooms_.find(room_code);
    if (!room) {
        send_(hdl, LobbyReply::watch_fail(LobbyReply::WatchFailure::room_not_found).to_line());
        return;
    }

    connections_.set_room_id(hdl, room_code);

    std::optional<Color> reconnected_color = room->try_reconnect(connections_.find(hdl)->id, account_id);
    if (reconnected_color) {
        send_(hdl, LobbyReply::matched(room_code, *reconnected_color).to_line());
        return;
    }

    room->add_member(connections_.find(hdl)->id, std::nullopt, account_id);

    SeatOccupancy occupancy = room->seat_occupancy();
    send_(hdl, LobbyReply::watch_joined(room_code, occupancy.white_occupied, occupancy.black_occupied).to_line());
}
