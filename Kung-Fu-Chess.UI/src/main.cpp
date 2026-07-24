#include "auth/AuthReply.h"
#include "Constants.h"
#include "engine/GameSnapshot.h"
#include "ImageCache.h"
#include "InputHandler.h"
#include "lobby/LobbyReply.h"
#include "LobbyScreen.h"
#include "LoginScreen.h"
#include "board/Types.h"
#include "UIConstants.h"
#include "UIManager.h"
#include "WebSocketGameGateway.h"

#include <chrono>
#include <optional>
#include <string>
#include <vector>

#include <opencv2/opencv.hpp>

namespace {

// How long each spin blocks pumping GUI/input events for; not the
// simulation's dt, which is measured separately from the real clock below.
constexpr int kPollMs = 1;

enum class UIState { LoggingIn, Lobby, InGame };

// LobbyScreen::Screen and UIManager::LobbySubScreen are deliberately separate
// enums (see UIManager.h) -- map explicitly rather than relying on their
// underlying values happening to line up.
UIManager::LobbySubScreen to_lobby_sub_screen(LobbyScreen::Screen screen) {
    switch (screen) {
        case LobbyScreen::Screen::choice: return UIManager::LobbySubScreen::choice;
        case LobbyScreen::Screen::searching: return UIManager::LobbySubScreen::searching;
        case LobbyScreen::Screen::watch_entry: return UIManager::LobbySubScreen::watch_entry;
    }
    return UIManager::LobbySubScreen::choice;
}

} // namespace

int main() {
    ImageCache images;
    UIManager ui(images, "assets/images/board.png");

    // Room routing is no longer URL-path based -- the room is assigned later via the
    // lobby protocol (LobbyCommand/LobbyReply) instead of the connection's WS resource.
    WebSocketGameGateway gateway("localhost", constants::kServerPort);

    const std::string window_name = "Kung Fu Chess";
    cv::namedWindow(window_name);

    LoginScreen login_screen(gateway, window_name);

    // Empty until login succeeds, mirroring LoginScreen's own on-demand construction:
    // only one of {LoginScreen, LobbyScreen, InputHandler}'s cv::setMouseCallback
    // registrations is ever live, so the next one must not be built until the state
    // transition that hands it the window's mouse events.
    std::optional<LobbyScreen> lobby_screen;
    std::optional<InputHandler> input;

    // Rendered until the first broadcast ever arrives (and, briefly, on early frames
    // before the connection is up). is_game_over has no in-class initializer, so this
    // must be explicitly initialized rather than default-constructed.
    const GameSnapshot placeholder{ constants::kBoardWidth, constants::kBoardHeight, /*pieces=*/{}, /*is_game_over=*/false };

    UIState state = UIState::LoggingIn;
    int rating = 0;
    std::optional<std::string> room_code;
    std::optional<Color> my_color;

    auto last_tick = std::chrono::steady_clock::now();
    while (true) {
        auto now = std::chrono::steady_clock::now();
        int dt_ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(now - last_tick).count());
        last_tick = now;

        if (state == UIState::LoggingIn) {
            std::optional<AuthReply> reply = gateway.latest_auth_reply();
            if (reply) {
                if (reply->kind() == AuthReply::Kind::ok) {
                    rating = *reply->rating();
                    state = UIState::Lobby;
                    lobby_screen.emplace(gateway, window_name);
                } else {
                    const std::string& reason = *reply->reason();
                    std::string message = reason == "bad_credentials" ? "Invalid username or password."
                        : reason == "username_taken" ? "Username already taken."
                        : reason == "already_logged_in" ? "Already logged in."
                        : reason;
                    login_screen.show_error(message);
                }
            }

            Img frame = ui.render_login(login_screen.username(), login_screen.password().size(),
                                         login_screen.active_field() == LoginScreen::Field::username,
                                         login_screen.error_message());
            cv::imshow(window_name, frame.get_mat());

            int key = cv::waitKey(kPollMs);
            if (key == 27) { // Esc quits
                break;
            }
            if (key != -1) {
                login_screen.handle_key(key);
            }
        } else if (state == UIState::Lobby) {
            std::optional<LobbyReply> reply = gateway.latest_lobby_reply();
            if (reply) {
                switch (reply->kind()) {
                    case LobbyReply::Kind::matched:
                        room_code = *reply->room_code();
                        my_color = *reply->color();
                        state = UIState::InGame;
                        input.emplace(gateway, constants::kBoardWidth, constants::kBoardHeight, window_name);
                        break;
                    case LobbyReply::Kind::watch_joined:
                        room_code = *reply->room_code();
                        my_color = std::nullopt; // spectator
                        state = UIState::InGame;
                        input.emplace(gateway, constants::kBoardWidth, constants::kBoardHeight, window_name);
                        break;
                    case LobbyReply::Kind::watch_fail:
                        lobby_screen->show_error(*reply->reason());
                        break;
                    case LobbyReply::Kind::timeout:
                        lobby_screen->back_to_choice();
                        break;
                    case LobbyReply::Kind::searching:
                        break; // LobbyScreen already moved itself to `searching` on click
                }
            }

            Img frame = ui.render_lobby(to_lobby_sub_screen(lobby_screen->screen()), lobby_screen->room_code(),
                                         lobby_screen->error_message());
            cv::imshow(window_name, frame.get_mat());

            int key = cv::waitKey(kPollMs);
            if (key == 27) { // Esc quits
                break;
            }
            if (key != -1) {
                lobby_screen->handle_key(key);
            }
        } else {
            // Once a first snapshot has arrived, it keeps rendering (frozen, if the
            // connection later drops) rather than reverting to the placeholder.
            std::optional<GameSnapshot> snapshot = gateway.latest_snapshot();
            std::vector<MoveRecord> move_history = snapshot ? snapshot->move_history : std::vector<MoveRecord>{};
            Img frame = ui.render(snapshot.value_or(placeholder), move_history, dt_ms);

            // Top-right corner of the board: clear of the score/history panel (left)
            // and the "Not connected" overlay (board's top-left).
            frame.put_text("Rating: " + std::to_string(rating),
                            ui_constants::kBoardOffsetX + constants::kBoardWidth * constants::kCellSizePx - 160, 30,
                            ui_constants::kScoreFontSize, ui_constants::kTextColor);

            const std::string role = my_color ? (*my_color == Color::w ? "White" : "Black") : "Spectator";
            frame.put_text("Room: " + *room_code + " | You are: " + role,
                            ui_constants::kBoardOffsetX + constants::kBoardWidth * constants::kCellSizePx - 160, 55,
                            ui_constants::kScoreFontSize, ui_constants::kTextColor);

            if (!gateway.is_connected()) {
                frame.put_text("Not connected to server", ui_constants::kBoardOffsetX + 40, 40,
                                ui_constants::kGameOverFontSize, ui_constants::kGameOverColor,
                                ui_constants::kGameOverThickness);
            }

            cv::imshow(window_name, frame.get_mat());

            if (cv::waitKey(kPollMs) == 27) { // Esc quits
                break;
            }
        }
    }

    cv::destroyAllWindows();
    return 0;
}
