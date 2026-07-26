#pragma once

#include "engine/GameSnapshot.h"
#include "ImageCache.h"
#include "Img.h"
#include "PieceAnimator.h"
#include "board/Position.h"

#include <opencv2/opencv.hpp>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

class UIManager {
public:
    enum class LobbySubScreen { choice, searching, watch_entry };

    UIManager(ImageCache& images, std::string board_image_path);

    Img render(const GameSnapshot& snapshot, const std::vector<MoveRecord>& move_history, int dt_ms,
               std::optional<Position> selected_cell = std::nullopt);

    Img render_login(const std::string& username, std::size_t password_length, bool username_field_active,
                      const std::string& error_message) const;

    Img render_lobby(LobbySubScreen screen, const std::string& room_code, const std::string& error_message) const;

private:
    void draw_pieces(Img& frame, const std::vector<PieceSnapshot>& pieces, int dt_ms);
    void draw_move_history(Img& frame, const std::vector<MoveRecord>& move_history, int board_height) const;
    void draw_axis_labels(Img& frame, int board_width, int board_height) const;
    void draw_score(Img& frame, int score_w, int score_b) const;
    void draw_game_over_message(Img& frame, int board_px_h) const;
    void draw_cooldown_overlay(Img& frame, int cell_x, int cell_y, double cooldown_progress) const;
    void draw_selection_highlight(Img& frame, Position selected_cell) const;
    void draw_text_field(Img& frame, const cv::Rect& box, const std::string& text, bool active) const;
    void draw_button(Img& frame, const cv::Rect& box, const std::string& label) const;

    ImageCache& images_;
    std::string board_image_path_;
    PieceAnimator animator_;
    std::optional<Img> resized_board_;
};
