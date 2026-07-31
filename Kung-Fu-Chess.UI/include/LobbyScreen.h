#pragma once

#include <string>

class WebSocketGameGateway;

class LobbyScreen {
public:
    enum class Screen { choice, searching, watch_entry };

    LobbyScreen(WebSocketGameGateway& gateway, const std::string& window_name);

    void handle_key(int key);

    void show_error(const std::string& message);

    void back_to_choice();

    Screen screen() const { return screen_; }
    const std::string& room_code() const { return room_code_; }
    const std::string& error_message() const { return error_message_; }

private:
    static void on_mouse(int event, int x, int y, int flags, void* userdata);
    void handle_click(int x, int y);
    void submit_watch();
    void submit_play();

    WebSocketGameGateway& gateway_;
    Screen screen_ = Screen::choice;
    std::string room_code_;
    std::string error_message_;
};
