#include "AuthReply.h"
#include "Constants.h"
#include "GameSnapshot.h"
#include "ImageCache.h"
#include "InputHandler.h"
#include "LoginScreen.h"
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

enum class UIState { LoggingIn, InGame };

} // namespace

int main() {
    ImageCache images;
    UIManager ui(images, "assets/images/board.png");

    // WebSocketGameGateway builds "ws://host:port" + path verbatim, so path must
    // carry its own leading '/' -- constants::kDefaultRoomId is the bare room id
    // (matching RoomIdUtils::from_resource's semantics), not a URL path.
    WebSocketGameGateway gateway("localhost", constants::kServerPort, "/" + constants::kDefaultRoomId);

    const std::string window_name = "Kung Fu Chess";
    cv::namedWindow(window_name);

    LoginScreen login_screen(gateway, window_name);

    // Empty until login succeeds: InputHandler's cv::setMouseCallback registration
    // must not steal the window's mouse events away from LoginScreen's own callback
    // while the LoggingIn state is still active.
    std::optional<InputHandler> input;

    // Rendered until the first broadcast ever arrives (and, briefly, on early frames
    // before the connection is up). is_game_over has no in-class initializer, so this
    // must be explicitly initialized rather than default-constructed.
    const GameSnapshot placeholder{ constants::kBoardWidth, constants::kBoardHeight, /*pieces=*/{}, /*is_game_over=*/false };

    UIState state = UIState::LoggingIn;
    int rating = 0;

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
                    state = UIState::InGame;
                    input.emplace(gateway, constants::kBoardWidth, constants::kBoardHeight, window_name);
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
