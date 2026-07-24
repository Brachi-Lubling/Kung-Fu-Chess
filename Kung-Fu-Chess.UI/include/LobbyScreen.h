#pragma once

#include <string>

class WebSocketGameGateway;

// Owns all three lobby sub-screens (choice / searching / watch-entry) as one internal
// Screen state, mirroring LoginScreen's static-trampoline cv::setMouseCallback pattern.
// Text entry (the watch room-code buffer) is driven by routing cv::waitKey() into
// handle_key() while this screen is active; rendering (step 2) and switching screens on
// a lobby reply (step 3, in main.cpp) live elsewhere -- this class only owns the lobby
// form itself. No cancel-search capability yet (not in the wire protocol).
class LobbyScreen {
public:
    enum class Screen { choice, searching, watch_entry };

    LobbyScreen(WebSocketGameGateway& gateway, const std::string& window_name);

    // Only acts while screen() == watch_entry; no-op otherwise. Printable ASCII
    // (32-126) appends to room_code_; 8/127 backspace; 13/10 (Enter) submits watch
    // (same as clicking Join) if room_code_ is non-empty.
    void handle_key(int key);

    // Mirrors LoginScreen::show_error; main.cpp calls this on a watch_fail reply.
    void show_error(const std::string& message);

    // main.cpp calls this on a timeout reply: returns to choice, clearing
    // room_code_/error_message_ so a retry starts clean.
    void back_to_choice();

    Screen screen() const { return screen_; }
    const std::string& room_code() const { return room_code_; }
    const std::string& error_message() const { return error_message_; }

private:
    static void on_mouse(int event, int x, int y, int flags, void* userdata);
    void handle_click(int x, int y);
    void submit_watch(); // no-op if room_code_ is empty

    WebSocketGameGateway& gateway_;
    Screen screen_ = Screen::choice;
    std::string room_code_;
    std::string error_message_;
};
