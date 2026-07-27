#include "Constants.h"
#include "AssetPaths.h"
#include "ImageCache.h"
#include "ScreenFlow.h"
#include "UIManager.h"
#include "UIText.h"
#include "WebSocketGameGateway.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>

#include <opencv2/opencv.hpp>

#include <windows.h>

namespace {

constexpr int kPollMs = 1;
constexpr int kNoKey = -1;
constexpr int kEscapeKey = 27;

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

void run() {
    ImageCache images;
    UIManager ui(images, asset_paths::kBoardImage);
    ui.preload_piece_sprites();

    WebSocketGameGateway gateway(constants::kServerHost, constants::kServerPort);

    const std::string& window_name = ui_text::kWindowTitle;
    cv::namedWindow(window_name);
    ScreenFlow flow(gateway, ui, window_name);

    auto last_tick = std::chrono::steady_clock::now();
    while (true) {
        const auto now = std::chrono::steady_clock::now();
        const int dt_ms =
            static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(now - last_tick).count());
        last_tick = now;

        cv::imshow(window_name, flow.next_frame(dt_ms).get_mat());

        const int key = cv::waitKey(kPollMs);
        if (key == kEscapeKey) {
            break;
        }
        if (key != kNoKey) {
            flow.handle_key(key);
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
        std::cerr << ui_text::kStoppedPrefix << e.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << ui_text::kStoppedPrefix << ui_text::kUnknownError << '\n';
        return 1;
    }
    return 0;
}
