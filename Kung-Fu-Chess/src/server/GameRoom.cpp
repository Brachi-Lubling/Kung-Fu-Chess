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
