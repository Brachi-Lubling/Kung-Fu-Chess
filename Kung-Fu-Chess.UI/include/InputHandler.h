#pragma once

#include "GameGateway.h"

#include <string>

class InputHandler {
public:
    InputHandler(GameGateway& gateway, int board_width, int board_height, const std::string& window_name);

private:
    static void on_mouse(int event, int x, int y, int flags, void* userdata);
    void handle_event(int event, int x, int y);

    GameGateway& gateway_;
    int board_width_;
    int board_height_;
};
