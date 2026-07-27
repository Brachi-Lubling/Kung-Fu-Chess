#pragma once

#include <opencv2/opencv.hpp>

#include "Constants.h"

namespace ui_constants {

inline constexpr int kHistoryPanelWidthPx = 260;
inline constexpr int kRankLabelMarginPx = 24;
inline constexpr int kFileLabelMarginPx = 24;
inline constexpr int kHeaderHeightPx = 70;

// Both side panels are the same width, which is what puts the board in the middle.
inline constexpr int kSidePanelWidthPx = kHistoryPanelWidthPx + kRankLabelMarginPx;
inline constexpr int kBoardOffsetX = kSidePanelWidthPx;
inline constexpr int kBoardOffsetY = kHeaderHeightPx;

// The engine reports piece positions in its own pixel unit; this is how big a cell is
// drawn on screen, chosen so the whole window fits a laptop display.
inline constexpr int kDisplayCellSizePx = 80;

inline constexpr int kDefaultBoardPxW = constants::kBoardWidth * kDisplayCellSizePx;
inline constexpr int kDefaultBoardPxH = constants::kBoardHeight * kDisplayCellSizePx;
inline constexpr int kCanvasWidthPx = kBoardOffsetX + kDefaultBoardPxW + kSidePanelWidthPx;
inline constexpr int kCanvasHeightPx = kBoardOffsetY + kDefaultBoardPxH + kFileLabelMarginPx;

inline constexpr int kLeftPanelX = 10;

inline constexpr int kHeaderTextY = 30;
inline constexpr int kHeaderAlertY = 58;
inline constexpr double kHeaderFontSize = 0.6;

inline constexpr int kPanelTitleY = kBoardOffsetY + 26;
inline constexpr int kPanelScoreY = kBoardOffsetY + 52;
inline constexpr double kPanelTitleFontSize = 0.7;
inline constexpr double kScoreFontSize = 0.5;

inline constexpr int kHistoryHeaderY = kBoardOffsetY + 86;
inline constexpr int kHistoryRowHeightPx = 22;
inline constexpr int kHistoryColumnOffsetX[] = { 0, 70, 140 };
inline constexpr double kHistoryFontSize = 0.5;

inline constexpr double kAxisLabelFontSize = 0.4;

inline constexpr int kSelectionThickness = 3;
inline constexpr double kGameOverFontSize = 1.5;
inline constexpr int kGameOverThickness = 3;

inline constexpr int kFormWidthPx = 300;
inline constexpr int kFormFieldHeightPx = 40;
inline constexpr int kFormButtonWidthPx = 140;
inline constexpr int kFormButtonGapPx = 20;
inline constexpr int kFormX = (kCanvasWidthPx - kFormWidthPx) / 2;
inline constexpr int kFormSecondButtonX = kFormX + kFormButtonWidthPx + kFormButtonGapPx;
inline constexpr int kFormFirstRowY = 300;
inline constexpr int kFormSecondRowY = 360;
inline constexpr int kFormThirdRowY = 420;
inline constexpr int kFormErrorY = 500;

inline const cv::Rect kLoginUsernameBoxRect(kFormX, kFormFirstRowY, kFormWidthPx, kFormFieldHeightPx);
inline const cv::Rect kLoginPasswordBoxRect(kFormX, kFormSecondRowY, kFormWidthPx, kFormFieldHeightPx);
inline const cv::Rect kLoginButtonRect(kFormX, kFormThirdRowY, kFormButtonWidthPx, kFormFieldHeightPx);
inline const cv::Rect kRegisterButtonRect(kFormSecondButtonX, kFormThirdRowY, kFormButtonWidthPx, kFormFieldHeightPx);
inline constexpr double kLoginFontSize = 0.6;
inline constexpr int kLoginFieldTextPaddingX = 10;

inline const cv::Rect kLobbyPlayButtonRect(kFormX, kFormFirstRowY, kFormButtonWidthPx, kFormFieldHeightPx);
inline const cv::Rect kLobbyWatchButtonRect(kFormSecondButtonX, kFormFirstRowY, kFormButtonWidthPx, kFormFieldHeightPx);
inline const cv::Rect kWatchRoomCodeBoxRect(kFormX, kFormSecondRowY, kFormWidthPx, kFormFieldHeightPx);
inline const cv::Rect kWatchJoinButtonRect(kFormX, kFormThirdRowY, kFormButtonWidthPx, kFormFieldHeightPx);
inline const cv::Rect kWatchBackButtonRect(kFormSecondButtonX, kFormThirdRowY, kFormButtonWidthPx, kFormFieldHeightPx);

inline const cv::Scalar kPanelBackgroundColor(255, 255, 255, 255);
inline const cv::Scalar kTextColor(0, 0, 0, 255);
inline const cv::Scalar kCooldownFillColor(0, 0, 255, 255);
inline const cv::Scalar kSelectionColor(0, 255, 255, 255);
inline const cv::Scalar kGameOverColor(0, 0, 255, 255);

}
