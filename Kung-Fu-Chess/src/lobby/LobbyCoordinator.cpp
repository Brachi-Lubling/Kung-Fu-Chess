#include "lobby/LobbyCoordinator.h"

#include <algorithm>

#include "Constants.h"
#include "allocator/GameAllocator.h"
#include "lobby/LobbyCommand.h"
#include "lobby/LobbyReply.h"

LobbyCoordinator::LobbyCoordinator(RoomRegistry& rooms, SessionStore& sessions, AccountStore& accounts,
                                    InstanceDirectory& instances, MatchHandoffStore& handoffs, SendFn send,
                                    RoomAllocator allocator, int capacity_per_instance, std::string instance_id,
                                    std::string host, uint16_t port)
    : rooms_(rooms), sessions_(sessions), accounts_(accounts), instances_(instances), handoffs_(handoffs),
      send_(std::move(send)), allocator_(std::move(allocator)), capacity_per_instance_(capacity_per_instance),
      instance_id_(std::move(instance_id)), host_(std::move(host)), port_(port) {
    if (!allocator_) {
        allocator_ = [this](const std::string& room_code) -> GameRoom& { return rooms_.get_or_create(room_code); };
    }
    report_heartbeat();
}

bool LobbyCoordinator::try_handle(ConnectionId id, int account_id, const std::string& line) {
    std::optional<LobbyCommand> lobby_command = LobbyCommand::from_line(line);
    if (!lobby_command) {
        return false;
    }
    switch (lobby_command->kind()) {
        case LobbyCommand::Kind::play:
            handle_play(id, account_id);
            break;
        case LobbyCommand::Kind::watch:
            handle_watch(id, account_id, *lobby_command->room_code());
            break;
        case LobbyCommand::Kind::resume:
            handle_resume(id, account_id, *lobby_command->room_code());
            break;
    }
    return true;
}

void LobbyCoordinator::tick(int milliseconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    matchmaking_.tick(milliseconds);

    ms_since_heartbeat_ += milliseconds;
    if (ms_since_heartbeat_ >= constants::kInstanceHeartbeatIntervalMs) {
        ms_since_heartbeat_ = 0;
        report_heartbeat();
    }
    for (auto it = waiting_account_ids_.begin(); it != waiting_account_ids_.end();) {
        const int account_id = *it;
        std::optional<long long> waiting_ms = matchmaking_.waiting_ms(account_id);
        if (waiting_ms && *waiting_ms >= constants::kMatchmakingTimeoutSeconds * 1000LL) {
            matchmaking_.cancel(account_id);
            std::optional<ConnectionId> waiting_id = sessions_.id_for_account(account_id);
            if (waiting_id) {
                send_(*waiting_id, LobbyReply::timeout().to_line());
            }
            it = waiting_account_ids_.erase(it);
        } else {
            ++it;
        }
    }
}

void LobbyCoordinator::handle_play(ConnectionId id, int account_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    const int rating = accounts_.rating(account_id);
    std::optional<int> matched_account_id = matchmaking_.enqueue(account_id, rating);
    std::optional<Match> match = matchmaking_.poll(account_id);
    if (!match) {
        if (std::find(waiting_account_ids_.begin(), waiting_account_ids_.end(), account_id) ==
            waiting_account_ids_.end()) {
            waiting_account_ids_.push_back(account_id);
        }
        send_(id, LobbyReply::searching().to_line());
        return;
    }

    // The chosen instance must be this one: choose_instance may pick a different live
    // instance that has room while this one is full, but a room can only be created
    // in this process's own RoomRegistry -- treating any non-null pick as "proceed"
    // would silently overshoot this instance's own capacity_per_instance.
    const std::vector<InstanceLoad> live_instances = instances_.live_instances();
    std::optional<std::string> chosen_instance = GameAllocator::choose_instance(live_instances, capacity_per_instance_);
    if (!chosen_instance || *chosen_instance != instance_id_) {
        // A different live instance has room: redirect there instead of failing
        // outright, so the target instance can seat both players without re-running
        // matchmaking. matched_account_id is only set on the call that completed the
        // pairing -- that's the one call with both account ids in hand to record the
        // handoff; the other player is notified directly within that same call.
        std::optional<InstanceLoad> target;
        if (chosen_instance) {
            auto it = std::find_if(live_instances.begin(), live_instances.end(),
                                    [&](const InstanceLoad& load) { return load.instance_id == *chosen_instance; });
            if (it != live_instances.end()) {
                target = *it;
            }
        }
        if (target) {
            if (matched_account_id) {
                const int white_id = match->color == Color::w ? account_id : *matched_account_id;
                const int black_id = match->color == Color::w ? *matched_account_id : account_id;
                handoffs_.put(MatchHandoff{ match->room_code, white_id, black_id });
            }
            const std::string redirect_line =
                LobbyReply::redirect(match->room_code, target->host, target->port).to_line();
            send_(id, redirect_line);
            if (matched_account_id) {
                waiting_account_ids_.erase(
                    std::remove(waiting_account_ids_.begin(), waiting_account_ids_.end(), *matched_account_id),
                    waiting_account_ids_.end());
                std::optional<ConnectionId> other_id = sessions_.id_for_account(*matched_account_id);
                if (other_id) {
                    send_(*other_id, redirect_line);
                }
            }
            return;
        }
        send_(id, LobbyReply::play_fail(LobbyReply::PlayFailure::server_busy).to_line());
        if (matched_account_id) {
            std::optional<ConnectionId> other_id = sessions_.id_for_account(*matched_account_id);
            if (other_id) {
                send_(*other_id, LobbyReply::play_fail(LobbyReply::PlayFailure::server_busy).to_line());
            }
        }
        return;
    }

    GameRoom& room = allocator_(match->room_code);
    sessions_.set_room_id(id, match->room_code);
    room.add_member(id, match->color, account_id);
    send_(id, LobbyReply::matched(match->room_code, match->color).to_line());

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
    std::optional<ConnectionId> other_id = sessions_.id_for_account(*matched_account_id);
    if (other_id) {
        sessions_.set_room_id(*other_id, other_match->room_code);
        room.add_member(*other_id, other_match->color, *matched_account_id);
        send_(*other_id, LobbyReply::matched(other_match->room_code, other_match->color).to_line());
    }
}

void LobbyCoordinator::handle_resume(ConnectionId id, int account_id, const std::string& room_code) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::optional<MatchHandoff> handoff = handoffs_.find(room_code);
    if (!handoff ||
        (account_id != handoff->white_account_id && account_id != handoff->black_account_id)) {
        send_(id, LobbyReply::play_fail(LobbyReply::PlayFailure::server_busy).to_line());
        return;
    }

    const Color color = account_id == handoff->white_account_id ? Color::w : Color::b;
    GameRoom& room = allocator_(room_code);
    sessions_.set_room_id(id, room_code);
    room.add_member(id, color, account_id);
    send_(id, LobbyReply::matched(room_code, color).to_line());

    const SeatOccupancy occupancy = room.seat_occupancy();
    if (occupancy.white_occupied && occupancy.black_occupied) {
        handoffs_.remove(room_code);
    }
}

void LobbyCoordinator::handle_watch(ConnectionId id, int account_id, const std::string& room_code) {
    GameRoom* room = rooms_.find(room_code);
    if (!room) {
        send_(id, LobbyReply::watch_fail(LobbyReply::WatchFailure::room_not_found).to_line());
        return;
    }

    sessions_.set_room_id(id, room_code);

    std::optional<Color> reconnected_color = room->try_reconnect(id, account_id);
    if (reconnected_color) {
        send_(id, LobbyReply::matched(room_code, *reconnected_color).to_line());
        return;
    }

    room->add_member(id, std::nullopt, account_id);

    SeatOccupancy occupancy = room->seat_occupancy();
    send_(id, LobbyReply::watch_joined(room_code, occupancy.white_occupied, occupancy.black_occupied).to_line());
}

void LobbyCoordinator::report_heartbeat() {
    instances_.report_heartbeat(instance_id_, host_, port_, static_cast<int>(rooms_.size()));
}
