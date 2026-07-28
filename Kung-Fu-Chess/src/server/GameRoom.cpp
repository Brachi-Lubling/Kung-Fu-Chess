#include "server/GameRoom.h"

#include <algorithm>
#include <iostream>

#include "Constants.h"
#include "protocol/ClientCommand.h"

namespace {

Color opponent_of(Color color) {
    return color == Color::w ? Color::b : Color::w;
}

std::optional<int> account_id_for_color(const std::unordered_map<ConnectionId, Member>& members, Color color) {
    for (const auto& [id, member] : members) {
        if (member.color == color) {
            return member.account_id;
        }
    }
    return std::nullopt;
}

}

GameRoom::GameRoom(Board board, long long move_ms_per_cell) : controller_(std::move(board), move_ms_per_cell) {
}

void GameRoom::tick(int milliseconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    clock_ms_ += milliseconds;
    bool was_game_over = controller_.game_over();
    controller_.wait(milliseconds);
    if (!was_game_over && controller_.game_over()) {
        record_result_locked(controller_.snapshot().winner);
    }
    forfeit_expired_disconnects_locked();
}

void GameRoom::apply_command(const std::string& line, std::optional<Color> acting_color) {
    std::lock_guard<std::mutex> lock(mutex_);
    apply_command_locked(line, acting_color);
}

void GameRoom::apply_command(ConnectionId id, const std::string& line) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = members_.find(id);
    std::optional<Color> acting_color = (it != members_.end()) ? it->second.color : std::nullopt;
    apply_command_locked(line, acting_color);
}

void GameRoom::apply_command_locked(const std::string& line, std::optional<Color> acting_color) {
    if (!acting_color) {
        return;
    }
    ClientCommand::apply(controller_, line, *acting_color);
}

GameSnapshot GameRoom::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return controller_.snapshot();
}

void GameRoom::add_member(ConnectionId id, std::optional<Color> color, int account_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    members_[id] = Member{ id, color, account_id };
}

void GameRoom::remove_member(ConnectionId id) {
    std::lock_guard<std::mutex> lock(mutex_);
    members_.erase(id);
}

void GameRoom::disconnect_member(ConnectionId id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = members_.find(id);
    if (it == members_.end()) {
        return;
    }
    if (!it->second.color.has_value()) {
        members_.erase(it);
        return;
    }
    it->second.disconnected = true;
    it->second.disconnected_at_ms = clock_ms_;
}

std::optional<Color> GameRoom::try_reconnect(ConnectionId new_id, int account_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = std::find_if(members_.begin(), members_.end(), [account_id](const auto& entry) {
        return entry.second.account_id == account_id && entry.second.disconnected;
    });
    if (it == members_.end()) {
        return std::nullopt;
    }

    Color color = *it->second.color;
    members_.erase(it);
    members_[new_id] = Member{ new_id, color, account_id };
    return color;
}

void GameRoom::forfeit_expired_disconnects_locked() {
    std::vector<ConnectionId> expired_ids;
    for (const auto& [id, member] : members_) {
        if (!member.color.has_value() || !member.disconnected) {
            continue;
        }
        long long elapsed_ms = clock_ms_ - member.disconnected_at_ms;
        if (elapsed_ms >= constants::kReconnectGracePeriodSeconds * 1000LL) {
            expired_ids.push_back(id);
        }
    }

    std::sort(expired_ids.begin(), expired_ids.end(), [this](ConnectionId a, ConnectionId b) {
        const Member& member_a = members_.at(a);
        const Member& member_b = members_.at(b);
        if (member_a.disconnected_at_ms != member_b.disconnected_at_ms) {
            return member_a.disconnected_at_ms < member_b.disconnected_at_ms;
        }
        return a < b;
    });

    for (ConnectionId id : expired_ids) {
        Color disconnected_color = *members_.at(id).color;
        if (!controller_.game_over()) {
            Color winner_color = opponent_of(disconnected_color);
            controller_.forfeit(winner_color);
            record_result_locked(winner_color);
        }
        members_.erase(id);
    }
}

void GameRoom::record_result_locked(std::optional<Color> winner_color) {
    if (pending_result_.has_value()) {
        return;
    }
    if (!winner_color.has_value()) {
        std::cerr << "GameRoom: game ended with no attributable winner (draw or missing member)\n";
        return;
    }
    std::optional<int> winner_account_id = account_id_for_color(members_, *winner_color);
    std::optional<int> loser_account_id = account_id_for_color(members_, opponent_of(*winner_color));
    if (winner_account_id.has_value() && loser_account_id.has_value()) {
        pending_result_ = GameResult{ *winner_account_id, *loser_account_id };
    } else {
        std::cerr << "GameRoom: game ended with no attributable winner (draw or missing member)\n";
    }
}

std::optional<GameResult> GameRoom::take_finished_result() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!pending_result_.has_value()) {
        return std::nullopt;
    }
    GameResult result = *pending_result_;
    pending_result_.reset();
    return result;
}

std::vector<Member> GameRoom::members() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Member> result;
    result.reserve(members_.size());
    for (const auto& [id, member] : members_) {
        result.push_back(member);
    }
    return result;
}

SeatOccupancy GameRoom::seat_occupancy() const {
    std::lock_guard<std::mutex> lock(mutex_);
    SeatOccupancy occupancy{ false, false };
    for (const auto& [id, member] : members_) {
        if (member.color == Color::w) {
            occupancy.white_occupied = true;
        } else if (member.color == Color::b) {
            occupancy.black_occupied = true;
        }
    }
    return occupancy;
}
