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
    // A click left of the board (panel + rank-label margin) becomes a
    // negative board x, which BoardMapper treats as outside the board.
    int board_x = x - ui_constants::kBoardOffsetX;
    std::optional<Position> cell = BoardMapper::pixel_to_cell(board_x, y, board_width_, board_height_);

    if (event == cv::EVENT_LBUTTONDOWN) {
        if (cell.has_value()) {
            gateway_.send(Command::click(cell->x, cell->y));
        } else {
            gateway_.send(Command::deselect()); // clicking outside the board cancels the selection
        }
    } else if (event == cv::EVENT_RBUTTONDOWN && cell.has_value()) {
        gateway_.send(Command::jump(cell->x, cell->y));
    }
}
