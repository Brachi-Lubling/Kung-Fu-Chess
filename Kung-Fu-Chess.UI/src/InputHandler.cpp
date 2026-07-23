#include "InputHandler.h"

#include "BoardMapper.h"
#include "UIConstants.h"

#include <opencv2/opencv.hpp>

InputHandler::InputHandler(Controller& controller, const std::string& window_name)
    : controller_(controller) {
    cv::setMouseCallback(window_name, &InputHandler::on_mouse, this);
}

void InputHandler::on_mouse(int event, int x, int y, int flags, void* userdata) {
    static_cast<InputHandler*>(userdata)->handle_event(event, x, y);
}

// Temporary: Controller now takes board cells, so the pixel-to-cell mapping that used
// to live inside Controller is done right here for now. A later step replaces this
// whole method with building a Command and sending it through a GameGateway.
void InputHandler::handle_event(int event, int x, int y) {
    // A click left of the board (panel + rank-label margin) becomes a
    // negative board x, which BoardMapper treats as outside the board.
    int board_x = x - ui_constants::kBoardOffsetX;
    std::optional<Position> cell = BoardMapper::pixel_to_cell(board_x, y, controller_.width(), controller_.height());

    if (event == cv::EVENT_LBUTTONDOWN) {
        if (cell.has_value()) {
            controller_.click(*cell);
        } else {
            controller_.deselect(); // clicking outside the board cancels the selection
        }
    } else if (event == cv::EVENT_RBUTTONDOWN && cell.has_value()) {
        controller_.jump(*cell);
    }
}
