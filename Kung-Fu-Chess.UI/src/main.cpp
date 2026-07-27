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
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include <opencv2/opencv.hpp>

#include <windows.h>

namespace {

constexpr int kPollMs = 1;

enum class UIState { LoggingIn, Lobby, InGame };

// Assets live next to the executable, so the game must not depend on the
// directory it happens to be launched from.
void move_to_executable_directory() {
    std::wstring path(MAX_PATH, L'\0');
    DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0 || length == path.size()) {
        return;
    }
    path.resize(length);

    std::error_code ec;
    std::filesystem::current_path(std::filesystem::path(path).parent_path(), ec);
}

std::string login_error_text(const std::string& reason) {
    if (reason == "bad_credentials") {
        return "Invalid username or password.";
    }
    if (reason == "username_taken") {
        return "Username already taken.";
    }
    if (reason == "already_logged_in") {
        return "Already logged in.";
    }
    return reason;
}

UIManager::LobbySubScreen to_lobby_sub_screen(LobbyScreen::Screen screen) {
    switch (screen) {
        case LobbyScreen::Screen::choice: return UIManager::LobbySubScreen::choice;
        case LobbyScreen::Screen::searching: return UIManager::LobbySubScreen::searching;
        case LobbyScreen::Screen::watch_entry: return UIManager::LobbySubScreen::watch_entry;
    }
    return UIManager::LobbySubScreen::choice;
}

void run() {
    ImageCache images;
    UIManager ui(images, "assets/images/board.png");

    WebSocketGameGateway gateway("localhost", constants::kServerPort);

    const std::string window_name = "Kung Fu Chess";
    cv::namedWindow(window_name);

    LoginScreen login_screen(gateway, window_name);

    std::optional<LobbyScreen> lobby_screen;
    std::optional<InputHandler> input;

    const GameSnapshot placeholder{ constants::kBoardWidth, constants::kBoardHeight, {}, false };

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
                    login_screen.show_error(login_error_text(reply->reason().value_or("")));
                }
            }

            Img frame = ui.render_login(login_screen.username(), login_screen.password().size(),
                                         login_screen.active_field() == LoginScreen::Field::username,
                                         login_screen.error_message());
            cv::imshow(window_name, frame.get_mat());

            int key = cv::waitKey(kPollMs);
            if (key == 27) {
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
                        my_color = std::nullopt;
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
                        break;
                }
            }

            Img frame = ui.render_lobby(to_lobby_sub_screen(lobby_screen->screen()), lobby_screen->room_code(),
                                         lobby_screen->error_message());
            cv::imshow(window_name, frame.get_mat());

            int key = cv::waitKey(kPollMs);
            if (key == 27) {
                break;
            }
            if (key != -1) {
                lobby_screen->handle_key(key);
            }
        } else {
            std::optional<GameSnapshot> snapshot = gateway.latest_snapshot();
            std::vector<MoveRecord> move_history = snapshot ? snapshot->move_history : std::vector<MoveRecord>{};
            Img frame = ui.render(snapshot.value_or(placeholder), move_history, dt_ms);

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

            if (cv::waitKey(kPollMs) == 27) {
                break;
            }
        }
    }

    cv::destroyAllWindows();
}

}

int main() {
    move_to_executable_directory();

    try {
        run();
    } catch (const std::exception& e) {
        std::cerr << "Kung Fu Chess stopped: " << e.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << "Kung Fu Chess stopped: unknown error\n";
        return 1;
    }
    return 0;
}
