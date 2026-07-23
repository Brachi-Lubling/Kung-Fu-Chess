#include "Constants.h"
#include "GameSnapshot.h"
#include "ImageCache.h"
#include "InputHandler.h"
#include "UIConstants.h"
#include "UIManager.h"
#include "WebSocketGameGateway.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>

#include <opencv2/opencv.hpp>

namespace {

// How long each spin blocks pumping GUI/input events for; not the
// simulation's dt, which is measured separately from the real clock below.
constexpr int kPollMs = 1;

// Placeholder until the server host/port become configurable; there is no standalone
// GameServer process to connect to yet, so this legitimately fails to connect for now.
constexpr uint16_t kServerPort = 9002;

} // namespace

int main() {
    ImageCache images;
    UIManager ui(images, "assets/images/board.png");

    WebSocketGameGateway gateway("localhost", kServerPort);

    const std::string window_name = "Kung Fu Chess";
    cv::namedWindow(window_name);

    InputHandler input(gateway, constants::kBoardWidth, constants::kBoardHeight, window_name);

    // Rendered until the first broadcast ever arrives (and, briefly, on early frames
    // before the connection is up). is_game_over has no in-class initializer, so this
    // must be explicitly initialized rather than default-constructed.
    const GameSnapshot placeholder{ constants::kBoardWidth, constants::kBoardHeight, /*pieces=*/{}, /*is_game_over=*/false };

    auto last_tick = std::chrono::steady_clock::now();
    while (true) {
        auto now = std::chrono::steady_clock::now();
        int dt_ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(now - last_tick).count());
        last_tick = now;

        // Once a first snapshot has arrived, it keeps rendering (frozen, if the
        // connection later drops) rather than reverting to the placeholder.
        std::optional<GameSnapshot> snapshot = gateway.latest_snapshot();
        std::vector<MoveRecord> move_history = snapshot ? snapshot->move_history : std::vector<MoveRecord>{};
        Img frame = ui.render(snapshot.value_or(placeholder), move_history, dt_ms);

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

    cv::destroyAllWindows();
    return 0;
}
