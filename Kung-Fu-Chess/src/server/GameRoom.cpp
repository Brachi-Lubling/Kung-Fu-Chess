#include "server/GameRoom.h"

#include "protocol/ClientCommand.h"

GameRoom::GameRoom(Board board, long long move_ms_per_cell) : controller_(std::move(board), move_ms_per_cell) {
}

void GameRoom::tick(int milliseconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    controller_.wait(milliseconds);
}

void GameRoom::apply_command(const std::string& line, std::optional<Color> acting_color) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!acting_color) {
        // Spectator: no seat, no command.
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
