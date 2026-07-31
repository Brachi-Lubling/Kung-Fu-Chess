#include "LobbyScreen.h"

#include "lobby/LobbyCommand.h"
#include "UIConstants.h"
#include "WebSocketGameGateway.h"

#include <opencv2/opencv.hpp>

LobbyScreen::LobbyScreen(WebSocketGameGateway& gateway, const std::string& window_name) : gateway_(gateway) {
    cv::setMouseCallback(window_name, &LobbyScreen::on_mouse, this);
}

void LobbyScreen::handle_key(int key) {
    if (screen_ == Screen::choice) {
        if (key == 13 || key == 10) {  // Play has no mouse-free path otherwise
            submit_play();
        }
        return;
    }

    if (screen_ != Screen::watch_entry) {
        return;
    }

    if (key >= 32 && key <= 126) {
        room_code_ += static_cast<char>(key);
    } else if (key == 8 || key == 127) {
        if (!room_code_.empty()) {
            room_code_.pop_back();
        }
    } else if (key == 13 || key == 10) {
        submit_watch();
    }
}

void LobbyScreen::show_error(const std::string& message) {
    error_message_ = message;
}

void LobbyScreen::back_to_choice() {
    screen_ = Screen::choice;
    room_code_.clear();
    error_message_.clear();
}

void LobbyScreen::on_mouse(int event, int x, int y, int flags, void* userdata) {
    if (event == cv::EVENT_LBUTTONDOWN) {
        static_cast<LobbyScreen*>(userdata)->handle_click(x, y);
    }
}

void LobbyScreen::handle_click(int x, int y) {
    const cv::Point p(x, y);

    if (screen_ == Screen::choice) {
        if (ui_constants::kLobbyPlayButtonRect.contains(p)) {
            submit_play();
        } else if (ui_constants::kLobbyWatchButtonRect.contains(p)) {
            screen_ = Screen::watch_entry;
            room_code_.clear();
            error_message_.clear();
        }
    } else if (screen_ == Screen::watch_entry) {
        if (ui_constants::kWatchJoinButtonRect.contains(p)) {
            submit_watch();
        } else if (ui_constants::kWatchBackButtonRect.contains(p)) {
            screen_ = Screen::choice;
            room_code_.clear();
            error_message_.clear();
        }
    }
}

void LobbyScreen::submit_watch() {
    if (room_code_.empty()) {
        return;
    }
    gateway_.send_lobby(LobbyCommand::watch(room_code_));
}

void LobbyScreen::submit_play() {
    gateway_.send_lobby(LobbyCommand::play());
    screen_ = Screen::searching;
}
