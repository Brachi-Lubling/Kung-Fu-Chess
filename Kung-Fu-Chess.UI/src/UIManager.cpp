#include "UIManager.h"

#include "BoardMapper.h"
#include "Constants.h"
#include "protocol/TokenUtils.h"
#include "UIConstants.h"
#include "UIText.h"

namespace {

int lerp(int from, int to, double t) {
    return static_cast<int>(from + (to - from) * t);
}

int right_panel_x(int board_px_w) {
    return ui_constants::kBoardOffsetX + board_px_w + ui_constants::kRankLabelMarginPx;
}

const std::string& color_name(Color color) {
    return color == Color::w ? ui_text::kWhite : ui_text::kBlack;
}

}

UIManager::UIManager(ImageCache& images, std::string board_image_path)
    : images_(images), board_image_path_(std::move(board_image_path)) {
}

void UIManager::preload_piece_sprites() {
    for (const std::string& path : animator_.all_frame_paths()) {
        images_.get_resized(path, ui_constants::kDisplayCellSizePx, ui_constants::kDisplayCellSizePx, true);
    }
}

Img UIManager::render(const GameSnapshot& snapshot, const SessionInfo& session, int dt_ms,
                       std::optional<Position> selected_cell) {
    const int board_px_w = snapshot.board_width * ui_constants::kDisplayCellSizePx;
    const int board_px_h = snapshot.board_height * ui_constants::kDisplayCellSizePx;

    if (!resized_board_.has_value()) {
        Img board_only = images_.get(board_image_path_).clone();
        board_only.resize(board_px_w, board_px_h);

        Img canvas = Img::blank(ui_constants::kBoardOffsetX + board_px_w + ui_constants::kSidePanelWidthPx,
                                 ui_constants::kBoardOffsetY + board_px_h + ui_constants::kFileLabelMarginPx,
                                 ui_constants::kPanelBackgroundColor);
        board_only.draw_on(canvas, ui_constants::kBoardOffsetX, ui_constants::kBoardOffsetY);
        resized_board_ = canvas;
    }
    Img frame = resized_board_->clone();

    draw_pieces(frame, snapshot.pieces, dt_ms);

    if (selected_cell.has_value()) {
        draw_selection_highlight(frame, *selected_cell);
    }

    if (snapshot.is_game_over) {
        draw_game_over_message(frame, board_px_h);
    }

    draw_axis_labels(frame, snapshot.board_width, snapshot.board_height);
    draw_header(frame, session);
    draw_side_panel(frame, snapshot, Color::b, ui_constants::kLeftPanelX);
    draw_side_panel(frame, snapshot, Color::w, right_panel_x(board_px_w));

    return frame;
}

Img UIManager::render_login(const std::string& username, std::size_t password_length, bool username_field_active,
                             const std::string& error_message) const {
    Img frame = Img::blank(ui_constants::kCanvasWidthPx, ui_constants::kCanvasHeightPx,
                            ui_constants::kPanelBackgroundColor);

    draw_text_field(frame, ui_constants::kLoginUsernameBoxRect, username, username_field_active);
    draw_text_field(frame, ui_constants::kLoginPasswordBoxRect, std::string(password_length, '*'),
                     !username_field_active);

    draw_button(frame, ui_constants::kLoginButtonRect, ui_text::kLoginButton);
    draw_button(frame, ui_constants::kRegisterButtonRect, ui_text::kRegisterButton);

    if (!error_message.empty()) {
        draw_centered_text(frame, error_message, ui_constants::kFormErrorY, ui_constants::kLoginFontSize,
                            ui_constants::kGameOverColor);
    }

    return frame;
}

Img UIManager::render_lobby(LobbyScreen::Screen screen, const std::string& room_code,
                             const std::string& error_message, const std::string& username, int rating) const {
    Img frame = Img::blank(ui_constants::kCanvasWidthPx, ui_constants::kCanvasHeightPx,
                            ui_constants::kPanelBackgroundColor);

    draw_centered_text(frame, ui_text::kGreetingPrefix + username + ui_text::kRatingLabel + std::to_string(rating),
                        ui_constants::kHeaderTextY, ui_constants::kHeaderFontSize, ui_constants::kTextColor);

    switch (screen) {
        case LobbyScreen::Screen::choice:
            draw_button(frame, ui_constants::kLobbyPlayButtonRect, ui_text::kPlayButton);
            draw_button(frame, ui_constants::kLobbyWatchButtonRect, ui_text::kWatchButton);
            break;
        case LobbyScreen::Screen::searching:
            draw_centered_text(frame, ui_text::kSearching, ui_constants::kFormFirstRowY,
                                ui_constants::kLoginFontSize, ui_constants::kTextColor);
            break;
        case LobbyScreen::Screen::watch_entry:
            draw_text_field(frame, ui_constants::kWatchRoomCodeBoxRect, room_code, true);
            draw_button(frame, ui_constants::kWatchJoinButtonRect, ui_text::kJoinButton);
            draw_button(frame, ui_constants::kWatchBackButtonRect, ui_text::kBackButton);

            if (!error_message.empty()) {
                draw_centered_text(frame, error_message, ui_constants::kFormErrorY, ui_constants::kLoginFontSize,
                                    ui_constants::kGameOverColor);
            }
            break;
    }

    return frame;
}

void UIManager::draw_header(Img& frame, const SessionInfo& session) const {
    const std::string role = session.my_color ? color_name(*session.my_color) : ui_text::kSpectator;
    draw_centered_text(frame,
                        ui_text::kRoomLabel + session.room_code + ui_text::kSeatLabel + role + ui_text::kRatingLabel +
                            std::to_string(session.rating),
                        ui_constants::kHeaderTextY, ui_constants::kHeaderFontSize, ui_constants::kTextColor);

    if (!session.connected) {
        draw_centered_text(frame, ui_text::kDisconnected, ui_constants::kHeaderAlertY,
                            ui_constants::kHeaderFontSize, ui_constants::kGameOverColor);
    }
}

void UIManager::draw_pieces(Img& frame, const std::vector<PieceSnapshot>& pieces, int dt_ms) {
    animator_.advance(dt_ms);

    for (const auto& piece : pieces) {
        int cell_x = ui_constants::kBoardOffsetX + BoardMapper::engine_to_display_px(lerp(
                                                        piece.pixels_location.x, piece.target_pixels_location.x,
                                                        piece.progress));
        int cell_y = ui_constants::kBoardOffsetY + BoardMapper::engine_to_display_px(lerp(
                                                        piece.pixels_location.y, piece.target_pixels_location.y,
                                                        piece.progress));

        if (piece.state == PieceState::short_rest) {
            draw_cooldown_overlay(frame, cell_x, cell_y, piece.cooldown_progress);
        }

        Img& sprite = images_.get_resized(animator_.frame_path(piece), ui_constants::kDisplayCellSizePx,
                                           ui_constants::kDisplayCellSizePx, true);

        int x = cell_x + (ui_constants::kDisplayCellSizePx - sprite.get_mat().cols) / 2;
        int y = cell_y + (ui_constants::kDisplayCellSizePx - sprite.get_mat().rows) / 2;
        sprite.draw_on(frame, x, y);
    }
}

void UIManager::draw_side_panel(Img& frame, const GameSnapshot& snapshot, Color color, int panel_x) const {
    frame.put_text(color_name(color), panel_x, ui_constants::kPanelTitleY, ui_constants::kPanelTitleFontSize,
                    ui_constants::kTextColor);
    frame.put_text(ui_text::kScoreLabel + std::to_string(color == Color::w ? snapshot.score_w : snapshot.score_b), panel_x,
                    ui_constants::kPanelScoreY, ui_constants::kScoreFontSize, ui_constants::kTextColor);

    draw_move_history(frame, snapshot.move_history, color, panel_x, snapshot.board_height);
}

void UIManager::draw_move_history(Img& frame, const std::vector<MoveRecord>& move_history, Color color, int panel_x,
                                   int board_height) const {
    const std::string headers[] = { ui_text::kHistoryTypeColumn, ui_text::kHistoryFromColumn, ui_text::kHistoryToColumn };
    for (int column = 0; column < 3; ++column) {
        frame.put_text(headers[column], panel_x + ui_constants::kHistoryColumnOffsetX[column],
                        ui_constants::kHistoryHeaderY, ui_constants::kHistoryFontSize, ui_constants::kTextColor);
    }

    const int last_row_y = ui_constants::kBoardOffsetY + board_height * ui_constants::kDisplayCellSizePx;
    int y = ui_constants::kHistoryHeaderY + ui_constants::kHistoryRowHeightPx;

    for (const MoveRecord& record : move_history) {
        if (record.color != color) {
            continue;
        }
        if (y > last_row_y) {
            break;
        }

        const std::string cells[] = { std::string(1, TokenUtils::char_from_piece_type(record.type)),
                                      BoardMapper::cell_to_algebraic(record.source, board_height),
                                      BoardMapper::cell_to_algebraic(record.destination, board_height) };
        for (int column = 0; column < 3; ++column) {
            frame.put_text(cells[column], panel_x + ui_constants::kHistoryColumnOffsetX[column], y,
                            ui_constants::kHistoryFontSize, ui_constants::kTextColor);
        }
        y += ui_constants::kHistoryRowHeightPx;
    }
}

void UIManager::draw_axis_labels(Img& frame, int board_width, int board_height) const {
    for (int x = 0; x < board_width; ++x) {
        std::string file(1, static_cast<char>('a' + x));
        int center_x = ui_constants::kBoardOffsetX + x * ui_constants::kDisplayCellSizePx + ui_constants::kDisplayCellSizePx / 2;
        frame.put_text(file, center_x - 5,
                        ui_constants::kBoardOffsetY + board_height * ui_constants::kDisplayCellSizePx +
                            ui_constants::kFileLabelMarginPx - 8,
                        ui_constants::kAxisLabelFontSize, ui_constants::kTextColor);
    }

    for (int y = 0; y < board_height; ++y) {
        std::string rank = std::to_string(board_height - y);
        int center_y = ui_constants::kBoardOffsetY + y * ui_constants::kDisplayCellSizePx + ui_constants::kDisplayCellSizePx / 2;
        frame.put_text(rank, ui_constants::kBoardOffsetX - ui_constants::kRankLabelMarginPx + 8, center_y + 5,
                        ui_constants::kAxisLabelFontSize, ui_constants::kTextColor);
    }
}

void UIManager::draw_game_over_message(Img& frame, int board_px_h) const {
    draw_centered_text(frame, ui_text::kGameOver, ui_constants::kBoardOffsetY + board_px_h / 2,
                        ui_constants::kGameOverFontSize, ui_constants::kGameOverColor,
                        ui_constants::kGameOverThickness);
}

void UIManager::draw_cooldown_overlay(Img& frame, int cell_x, int cell_y, double cooldown_progress) const {
    int red_height = static_cast<int>(ui_constants::kDisplayCellSizePx * cooldown_progress);
    frame.draw_rectangle(cell_x, cell_y + ui_constants::kDisplayCellSizePx - red_height, ui_constants::kDisplayCellSizePx, red_height,
                          ui_constants::kCooldownFillColor, cv::FILLED);
}

void UIManager::draw_selection_highlight(Img& frame, Position selected_cell) const {
    frame.draw_rectangle(ui_constants::kBoardOffsetX + selected_cell.x * ui_constants::kDisplayCellSizePx,
                          ui_constants::kBoardOffsetY + selected_cell.y * ui_constants::kDisplayCellSizePx,
                          ui_constants::kDisplayCellSizePx, ui_constants::kDisplayCellSizePx, ui_constants::kSelectionColor,
                          ui_constants::kSelectionThickness);
}

void UIManager::draw_text_field(Img& frame, const cv::Rect& box, const std::string& text, bool active) const {
    const cv::Scalar border_color = active ? ui_constants::kSelectionColor : ui_constants::kTextColor;
    const int border_thickness = active ? ui_constants::kSelectionThickness : 1;
    frame.draw_rectangle(box.x, box.y, box.width, box.height, border_color, border_thickness);

    frame.put_text(text, box.x + ui_constants::kLoginFieldTextPaddingX, box.y + box.height / 2 + 6,
                    ui_constants::kLoginFontSize, ui_constants::kTextColor);
}

void UIManager::draw_button(Img& frame, const cv::Rect& box, const std::string& label) const {
    frame.draw_rectangle(box.x, box.y, box.width, box.height, ui_constants::kTextColor);

    int baseline = 0;
    cv::Size text_size = cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, ui_constants::kLoginFontSize, 1, &baseline);
    int x = box.x + (box.width - text_size.width) / 2;
    int y = box.y + (box.height + text_size.height) / 2;
    frame.put_text(label, x, y, ui_constants::kLoginFontSize, ui_constants::kTextColor);
}

void UIManager::draw_centered_text(Img& frame, const std::string& text, int y, double font_size,
                                    const cv::Scalar& color, int thickness) const {
    int baseline = 0;
    cv::Size text_size = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, font_size, thickness, &baseline);
    frame.put_text(text, (frame.get_mat().cols - text_size.width) / 2, y, font_size, color, thickness);
}
