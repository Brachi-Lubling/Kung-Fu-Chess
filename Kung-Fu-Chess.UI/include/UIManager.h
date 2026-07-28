#pragma once

#include "engine/GameSnapshot.h"
#include "ImageCache.h"
#include "Img.h"
#include "LobbyScreen.h"
#include "PieceAnimator.h"
#include "board/Position.h"
#include "board/Types.h"

#include <opencv2/opencv.hpp>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

class UIManager {
public:
    struct SessionInfo {
        std::string room_code;
        std::optional<Color> my_color;
        int rating = 0;
        bool connected = true;
    };

    UIManager(ImageCache& images, std::string board_image_path);

    void preload_piece_sprites();

    Img render(const GameSnapshot& snapshot, const SessionInfo& session, int dt_ms,
               std::optional<Position> selected_cell = std::nullopt);

    Img render_login(const std::string& username, std::size_t password_length, bool username_field_active,
                      const std::string& error_message) const;

    Img render_lobby(LobbyScreen::Screen screen, const std::string& room_code, const std::string& error_message,
                      const std::string& username, int rating) const;

private:
    void draw_header(Img& frame, const SessionInfo& session) const;
    void draw_pieces(Img& frame, const std::vector<PieceSnapshot>& pieces, int dt_ms);
    void draw_side_panel(Img& frame, const GameSnapshot& snapshot, Color color, int panel_x) const;
    void draw_move_history(Img& frame, const std::vector<MoveRecord>& move_history, Color color, int panel_x,
                            int board_height) const;
    void draw_axis_labels(Img& frame, int board_width, int board_height) const;
    void draw_game_over_message(Img& frame, int board_px_h) const;
    void draw_cooldown_overlay(Img& frame, int cell_x, int cell_y, double cooldown_progress) const;
    void draw_selection_highlight(Img& frame, Position selected_cell) const;
    void draw_text_field(Img& frame, const cv::Rect& box, const std::string& text, bool active) const;
    void draw_button(Img& frame, const cv::Rect& box, const std::string& label) const;
    void draw_centered_text(Img& frame, const std::string& text, int y, double font_size, const cv::Scalar& color,
                             int thickness = 1) const;

    ImageCache& images_;
    std::string board_image_path_;
    PieceAnimator animator_;
    std::optional<Img> resized_board_;
};
