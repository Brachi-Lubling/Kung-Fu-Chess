#pragma once

#include "board/Types.h"
#include "engine/GameSnapshot.h"
#include "Img.h"
#include "InputHandler.h"
#include "LobbyScreen.h"
#include "LoginScreen.h"
#include "lobby/LobbyReply.h"

#include <optional>
#include <string>

class UIManager;
class WebSocketGameGateway;

// Owns which screen the player is on, and what the server's replies do to that.
class ScreenFlow {
public:
    ScreenFlow(WebSocketGameGateway& gateway, UIManager& ui, std::string window_name);

    Img next_frame(int dt_ms);

    void handle_key(int key);

private:
    enum class Screen { logging_in, lobby, in_game };

    void consume_auth_reply();
    void consume_lobby_reply();
    void pump_reconnect();
    void handle_redirect(const LobbyReply& reply);
    void enter_lobby(int rating);
    void enter_game(const LobbyReply& reply);

    Img render_login();
    Img render_lobby();
    Img render_game(int dt_ms);

    WebSocketGameGateway& gateway_;
    UIManager& ui_;
    std::string window_name_;

    Screen screen_ = Screen::logging_in;
    LoginScreen login_screen_;
    std::optional<LobbyScreen> lobby_screen_;
    std::optional<InputHandler> input_;

    int rating_ = 0;
    std::string room_code_;
    std::optional<Color> my_color_;

    // Set while a lobby_redirect is being followed: the gateway has been pointed at
    // the target instance and we're waiting for it to connect, re-authenticate, and
    // resume the match already reserved there -- all before the player sees anything.
    bool reconnecting_ = false;
    bool auth_resent_ = false;
    std::optional<std::string> pending_resume_room_code_;
};
