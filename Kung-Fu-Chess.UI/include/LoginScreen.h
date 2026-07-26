#pragma once

#include <string>

class WebSocketGameGateway;

class LoginScreen {
public:
    enum class Field { username, password };

    LoginScreen(WebSocketGameGateway& gateway, const std::string& window_name);

    void handle_key(int key);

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
