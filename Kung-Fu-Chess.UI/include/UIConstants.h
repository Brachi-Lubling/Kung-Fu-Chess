#pragma once

#include <opencv2/opencv.hpp>

namespace ui_constants {

inline constexpr int kHistoryPanelWidthPx = 260;
inline constexpr int kHistoryHeaderY = 70;
inline constexpr int kHistoryRowHeightPx = 22;
inline constexpr int kHistoryColumnX[] = { 10, 80, 130, 190 };
inline constexpr double kHistoryFontSize = 0.5;

inline constexpr int kScoreY = 20;
inline constexpr int kScoreRowHeightPx = 22;
inline constexpr double kScoreFontSize = 0.5;

inline constexpr int kRankLabelMarginPx = 24;
inline constexpr int kFileLabelMarginPx = 24;
inline constexpr double kAxisLabelFontSize = 0.4;

inline constexpr int kBoardOffsetX = kHistoryPanelWidthPx + kRankLabelMarginPx;

inline constexpr int kSelectionThickness = 3;
inline constexpr double kGameOverFontSize = 1.5;
inline constexpr int kGameOverThickness = 3;

inline const cv::Rect kLoginUsernameBoxRect(392, 300, 300, 40);
inline const cv::Rect kLoginPasswordBoxRect(392, 360, 300, 40);
inline const cv::Rect kLoginButtonRect(392, 420, 140, 40);
inline const cv::Rect kRegisterButtonRect(552, 420, 140, 40);
inline constexpr double kLoginFontSize = 0.6;
inline constexpr int kLoginFieldTextPaddingX = 10;
inline constexpr int kLoginErrorY = 500;

inline const cv::Rect kLobbyPlayButtonRect(392, 600, 140, 40);
inline const cv::Rect kLobbyWatchButtonRect(552, 600, 140, 40);
inline const cv::Rect kWatchRoomCodeBoxRect(392, 660, 300, 40);
inline const cv::Rect kWatchJoinButtonRect(392, 720, 140, 40);
inline const cv::Rect kWatchBackButtonRect(552, 720, 140, 40);
inline constexpr int kWatchErrorY = 800;

inline const cv::Scalar kPanelBackgroundColor(255, 255, 255, 255);
inline const cv::Scalar kTextColor(0, 0, 0, 255);
inline const cv::Scalar kCooldownFillColor(0, 0, 255, 255);
inline const cv::Scalar kSelectionColor(0, 255, 255, 255);
inline const cv::Scalar kGameOverColor(0, 0, 255, 255);

}
