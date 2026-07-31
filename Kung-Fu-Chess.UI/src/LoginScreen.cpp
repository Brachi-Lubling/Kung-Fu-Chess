#include "LoginScreen.h"

#include "auth/AuthCommand.h"
#include "UIConstants.h"
#include "WebSocketGameGateway.h"

#include <opencv2/opencv.hpp>

LoginScreen::LoginScreen(WebSocketGameGateway& gateway, const std::string& window_name) : gateway_(gateway) {
    cv::setMouseCallback(window_name, &LoginScreen::on_mouse, this);
}

void LoginScreen::handle_key(int key) {
    std::string& active_text = (active_field_ == Field::username) ? username_ : password_;

    if (key >= 32 && key <= 126) {
        active_text += static_cast<char>(key);
    } else if (key == 8 || key == 127) {
        if (!active_text.empty()) {
            active_text.pop_back();
        }
    } else if (key == 9) {
        active_field_ = (active_field_ == Field::username) ? Field::password : Field::username;
    } else if (key == 13 || key == 10) {
        submit(false);
    } else if (key == 18) {  // Ctrl+R -- Register has no mouse-free path otherwise
        submit(true);
    }
}

void LoginScreen::show_error(const std::string& message) {
    error_message_ = message;
}

void LoginScreen::on_mouse(int event, int x, int y, int flags, void* userdata) {
    if (event == cv::EVENT_LBUTTONDOWN) {
        static_cast<LoginScreen*>(userdata)->handle_click(x, y);
    }
}

void LoginScreen::handle_click(int x, int y) {
    const cv::Point p(x, y);
    if (ui_constants::kLoginUsernameBoxRect.contains(p)) {
        active_field_ = Field::username;
    } else if (ui_constants::kLoginPasswordBoxRect.contains(p)) {
        active_field_ = Field::password;
    } else if (ui_constants::kLoginButtonRect.contains(p)) {
        submit(false);
    } else if (ui_constants::kRegisterButtonRect.contains(p)) {
        submit(true);
    }
}

void LoginScreen::submit(bool as_register) {
    gateway_.send_auth(as_register ? AuthCommand::register_account(username_, password_)
                                    : AuthCommand::login(username_, password_));
}
