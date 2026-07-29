#include "ScreenFlow.h"

#include "auth/AuthCommand.h"
#include "auth/AuthReply.h"
#include "Constants.h"
#include "lobby/LobbyCommand.h"
#include "UIManager.h"
#include "UIText.h"
#include "WebSocketGameGateway.h"

namespace {

std::string login_error_text(std::optional<AuthReply::Reason> reason) {
    switch (reason.value_or(AuthReply::Reason::unknown)) {
        case AuthReply::Reason::bad_credentials:
            return ui_text::kBadCredentials;
        case AuthReply::Reason::username_taken:
            return ui_text::kUsernameTaken;
        case AuthReply::Reason::already_logged_in:
            return ui_text::kAlreadyLoggedIn;
        case AuthReply::Reason::unknown:
            break;
    }
    return ui_text::kSignInFailed;
}

std::string watch_error_text(std::optional<LobbyReply::WatchFailure> failure) {
    switch (failure.value_or(LobbyReply::WatchFailure::unknown)) {
        case LobbyReply::WatchFailure::room_not_found:
            return ui_text::kRoomNotFound;
        case LobbyReply::WatchFailure::unknown:
            break;
    }
    return ui_text::kWatchFailed;
}

std::optional<Position> selected_cell_of(const GameSnapshot& snapshot, std::optional<Color> my_color) {
    if (!my_color) {
        return std::nullopt;
    }
    return *my_color == Color::w ? snapshot.selected_w : snapshot.selected_b;
}

const GameSnapshot& empty_board() {
    static const GameSnapshot placeholder{ constants::kBoardWidth, constants::kBoardHeight, {}, false };
    return placeholder;
}

}

ScreenFlow::ScreenFlow(WebSocketGameGateway& gateway, UIManager& ui, std::string window_name)
    : gateway_(gateway), ui_(ui), window_name_(std::move(window_name)), login_screen_(gateway, window_name_) {
}

Img ScreenFlow::next_frame(int dt_ms) {
    switch (screen_) {
        case Screen::logging_in:
            consume_auth_reply();
            break;
        case Screen::lobby:
            if (reconnecting_) {
                pump_reconnect();
            } else {
                consume_lobby_reply();
            }
            break;
        case Screen::in_game:
            break;
    }

    switch (screen_) {
        case Screen::logging_in:
            return render_login();
        case Screen::lobby:
            return render_lobby();
        case Screen::in_game:
            break;
    }
    return render_game(dt_ms);
}

void ScreenFlow::handle_key(int key) {
    switch (screen_) {
        case Screen::logging_in:
            login_screen_.handle_key(key);
            break;
        case Screen::lobby:
            lobby_screen_->handle_key(key);
            break;
        case Screen::in_game:
            break;
    }
}

void ScreenFlow::consume_auth_reply() {
    std::optional<AuthReply> reply = gateway_.latest_auth_reply();
    if (!reply) {
        return;
    }

    if (reply->kind() == AuthReply::Kind::ok) {
        enter_lobby(*reply->rating());
    } else {
        login_screen_.show_error(login_error_text(reply->reason()));
    }
}

void ScreenFlow::consume_lobby_reply() {
    std::optional<LobbyReply> reply = gateway_.latest_lobby_reply();
    if (!reply) {
        return;
    }

    switch (reply->kind()) {
        case LobbyReply::Kind::matched:
        case LobbyReply::Kind::watch_joined:
            enter_game(*reply);
            break;
        case LobbyReply::Kind::watch_fail:
            lobby_screen_->show_error(watch_error_text(reply->reason()));
            break;
        case LobbyReply::Kind::play_fail:
            // The choice screen has no error-message surface (only watch_entry does);
            // mirror timeout's existing handling and let the player just try again.
            lobby_screen_->back_to_choice();
            break;
        case LobbyReply::Kind::redirect:
            handle_redirect(*reply);
            break;
        case LobbyReply::Kind::timeout:
            lobby_screen_->back_to_choice();
            break;
        case LobbyReply::Kind::searching:
            break;
    }
}

void ScreenFlow::handle_redirect(const LobbyReply& reply) {
    pending_resume_room_code_ = *reply.room_code();
    reconnecting_ = true;
    auth_resent_ = false;
    gateway_.reconnect(*reply.host(), *reply.port());
}

void ScreenFlow::pump_reconnect() {
    if (!gateway_.is_connected()) {
        return;
    }

    if (!auth_resent_) {
        gateway_.send_auth(AuthCommand::login(login_screen_.username(), login_screen_.password()));
        auth_resent_ = true;
        return;
    }

    std::optional<AuthReply> auth_reply = gateway_.latest_auth_reply();
    if (!auth_reply) {
        return;
    }

    reconnecting_ = false;
    if (auth_reply->kind() != AuthReply::Kind::ok) {
        // Same "no error surface on this screen" limitation as play_fail above --
        // just let the player try again from the choice screen.
        lobby_screen_->back_to_choice();
        pending_resume_room_code_.reset();
        return;
    }

    gateway_.send_lobby(LobbyCommand::resume(*pending_resume_room_code_));
    pending_resume_room_code_.reset();
}

void ScreenFlow::enter_lobby(int rating) {
    rating_ = rating;
    screen_ = Screen::lobby;
    lobby_screen_.emplace(gateway_, window_name_);
}

void ScreenFlow::enter_game(const LobbyReply& reply) {
    room_code_ = *reply.room_code();
    my_color_ = reply.color();
    screen_ = Screen::in_game;
    input_.emplace(gateway_, constants::kBoardWidth, constants::kBoardHeight, window_name_);
}

Img ScreenFlow::render_login() {
    return ui_.render_login(login_screen_.username(), login_screen_.password().size(),
                             login_screen_.active_field() == LoginScreen::Field::username,
                             login_screen_.error_message());
}

Img ScreenFlow::render_lobby() {
    return ui_.render_lobby(lobby_screen_->screen(), lobby_screen_->room_code(), lobby_screen_->error_message(),
                             login_screen_.username(), rating_);
}

Img ScreenFlow::render_game(int dt_ms) {
    std::optional<GameSnapshot> snapshot = gateway_.latest_snapshot();
    const GameSnapshot& view = snapshot ? *snapshot : empty_board();
    const UIManager::SessionInfo session{ room_code_, my_color_, rating_, gateway_.is_connected() };

    return ui_.render(view, session, dt_ms, selected_cell_of(view, my_color_));
}
