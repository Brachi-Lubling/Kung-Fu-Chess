#pragma once

#include <string>

class WebSocketGameGateway;

// Owns the login/register form: the username/password text buffers, which field is
// active, and the current error message. Registers its own cv::setMouseCallback against
// a fixed set of layout rects (UIConstants) for hit-testing, mirroring InputHandler's
// static-trampoline pattern. Text entry is driven by routing cv::waitKey() into
// handle_key() while this screen is active; rendering (step 3) and switching screens on
// a successful login (step 4, in main.cpp) live elsewhere -- this class only owns the
// form itself.
class LoginScreen {
public:
    enum class Field { username, password };

    LoginScreen(WebSocketGameGateway& gateway, const std::string& window_name);

    // Routes a cv::waitKey() return value here only while this screen is active.
    // Printable ASCII (32-126) appends to the active field; 8/127 backspace;
    // 9 (Tab) toggles the active field; 13/10 (Enter) submits as login.
    void handle_key(int key);

    // Call once per frame after polling gateway.latest_auth_reply(): if it's a
    // fresh `fail` reply, updates the on-screen error message. (The actual
    // state-transition-on-`ok` logic lives in main.cpp's loop, not here --
    // this class only owns the login form itself.)
    void show_error(const std::string& message);

    const std::string& username() const { return username_; }
    const std::string& password() const { return password_; }
    Field active_field() const { return active_field_; }
    const std::string& error_message() const { return error_message_; }

private:
    static void on_mouse(int event, int x, int y, int flags, void* userdata);
    void handle_click(int x, int y);
    void submit(bool as_register);

    WebSocketGameGateway& gateway_;
    std::string username_;
    std::string password_;
    Field active_field_ = Field::username;
    std::string error_message_;
};
