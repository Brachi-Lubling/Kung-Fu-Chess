#include "InputHandler.h"

#include "BoardMapper.h"
#include "protocol/Command.h"
#include "UIConstants.h"

#include <opencv2/opencv.hpp>

InputHandler::InputHandler(GameGateway& gateway, int board_width, int board_height, const std::string& window_name)
    : gateway_(gateway), board_width_(board_width), board_height_(board_height) {
    cv::setMouseCallback(window_name, &InputHandler::on_mouse, this);
}

void InputHandler::on_mouse(int event, int x, int y, int flags, void* userdata) {
    static_cast<InputHandler*>(userdata)->handle_event(event, x, y);
}

void InputHandler::handle_event(int event, int x, int y) {
    int board_x = x - ui_constants::kBoardOffsetX;
    int board_y = y - ui_constants::kBoardOffsetY;
    std::optional<Position> cell = BoardMapper::pixel_to_cell(board_x, board_y, board_width_, board_height_);

    if (event == cv::EVENT_LBUTTONDOWN) {
        if (cell.has_value()) {
            gateway_.send(Command::click(cell->x, cell->y));
        } else {
            gateway_.send(Command::deselect());
        }
    } else if (event == cv::EVENT_RBUTTONDOWN && cell.has_value()) {
        gateway_.send(Command::jump(cell->x, cell->y));
    }
}
