#pragma once
// Layout and navigation arithmetic for the borderless playlist popup.
// Kept independent of Win32 so the edge cases can be regression-tested.
#include <algorithm>
#include <cstddef>

namespace playlistpopup {
constexpr int kMinVerticalPadding = 6;
constexpr int kHighlightInset = 4;
struct RowMetrics {
    int rowHeight;
    float fontPixels;
};
// Fixed, readable physical pixel fonts, matched to the three player heights
// (120 / 168 / 240). All paint, scroll and hit testing use the same metrics.
inline constexpr RowMetrics MetricsForHeight(int height) {
    return height < 144 ? RowMetrics{15, 11.0f}
         : height < 204 ? RowMetrics{17, 12.5f}
                        : RowMetrics{20, 13.5f};
}
constexpr int kWheelRows = 3;
constexpr int kFastWheelRows = 10 * kWheelRows;
constexpr int kTextMargin = 12;    // Same symmetrical inset as the i-popup
constexpr int kColumnGap = 7;     // Clear space between index and filename

// High Contrast White: the text does not inherit the theme color offset.
// Background, hover and selection remain theme-tinted.
struct TextRgb { int r, g, b; };
inline constexpr TextRgb kFilenameInk{255, 255, 255};
inline constexpr TextRgb kNumberInk{225, 231, 239};
inline constexpr TextRgb kSelectedNumberInk{240, 244, 250};

// One fixed filename origin for the entire popup. The index is drawn in a
// separate right-aligned column, so "1.", "10." and "100." never shift names.
struct TextColumns {
    int numberLeft;
    int numberWidth;
    int filenameLeft;
    int filenameWidth;
};
inline TextColumns CalculateTextColumns(int clientWidth, int measuredNumberWidth) {
    const int numberWidth = std::max(18, measuredNumberWidth + 4);
    const int filenameLeft = kTextMargin + numberWidth + kColumnGap;
    return {kTextMargin, numberWidth, filenameLeft,
            std::max(0, clientWidth - kTextMargin - filenameLeft)};
}

// Fit the painted filename (rightmost ink relative to its column origin),
// keeping only the standard right margin. No fixed minimum popup width.
inline int ContentWidth(int measuredNumberWidth, int filenameInkRight) {
    const auto columns = CalculateTextColumns(0, measuredNumberWidth);
    return columns.filenameLeft + std::max(1, filenameInkRight) + kTextMargin;
}
inline int FitWidth(int contentWidth, int availableWidth) {
    return std::max(1, std::min(contentWidth,
        availableWidth > 0 ? availableWidth : contentWidth));
}

inline int VisibleRows(int clientHeight) {
    const auto metrics = MetricsForHeight(clientHeight);
    return std::max(1, (clientHeight - 2 * kMinVerticalPadding) / metrics.rowHeight);
}
inline int TopPadding(int clientHeight) {
    return std::max(0, (clientHeight - VisibleRows(clientHeight) *
                        MetricsForHeight(clientHeight).rowHeight) / 2);
}
inline int RowTop(int row, int clientHeight) {
    return TopPadding(clientHeight) + row * MetricsForHeight(clientHeight).rowHeight;
}
inline int MaxScroll(std::size_t count, int clientHeight) {
    return std::max(0, static_cast<int>(count) - VisibleRows(clientHeight));
}
inline int ClampScroll(int scroll, std::size_t count, int clientHeight) {
    return std::clamp(scroll, 0, MaxScroll(count, clientHeight));
}
inline int InitialScroll(std::size_t selected, std::size_t count, int clientHeight) {
    return ClampScroll(static_cast<int>(selected) - VisibleRows(clientHeight) / 2,
                       count, clientHeight);
}
inline int EnsureVisible(int scroll, std::size_t selected, std::size_t count, int clientHeight) {
    if (!count) return 0;
    const int rows = VisibleRows(clientHeight);
    int result = ClampScroll(scroll, count, clientHeight);
    const int index = static_cast<int>(selected);
    if (index < result) result = index;
    else if (index >= result + rows) result = index - rows + 1;
    return ClampScroll(result, count, clientHeight);
}
// Keep the current track visible when the popup shrinks if it was in view
// before. Deliberate browsing away from the active track remains undisturbed.
inline int ResizeScroll(int scroll, std::size_t selected, std::size_t count,
                        int oldHeight, int newHeight) {
    const int oldFirst = ClampScroll(scroll, count, oldHeight);
    const int index = static_cast<int>(selected);
    if (selected < count && index >= oldFirst && index < oldFirst + VisibleRows(oldHeight))
        return EnsureVisible(scroll, selected, count, newHeight);
    return ClampScroll(scroll, count, newHeight);
}
inline int WheelNotches(int delta, int& remainder) {
    constexpr int kWheelDelta = 120; // Win32 WHEEL_DELTA
    remainder += delta;
    const int notches = remainder / kWheelDelta;
    remainder -= notches * kWheelDelta;
    return notches;
}
inline int ScrollWheel(int scroll, int notches, std::size_t count, int clientHeight,
                       bool fast = false) {
    return ClampScroll(scroll - notches * (fast ? kFastWheelRows : kWheelRows),
                       count, clientHeight);
}
inline int RowAt(int x, int y, int width, int height, int scroll, std::size_t count) {
    const int top = TopPadding(height);
    const auto metrics = MetricsForHeight(height);
    if (x < kHighlightInset || x >= width - kHighlightInset ||
        y < top || y >= height) return -1;
    const int row = (y - top) / metrics.rowHeight;
    if (row >= VisibleRows(height)) return -1;
    const int index = scroll + row;
    return index >= 0 && static_cast<std::size_t>(index) < count ? index : -1;
}
} // namespace playlistpopup
