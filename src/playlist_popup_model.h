#pragma once
// Layout and navigation arithmetic for the borderless playlist popup.
// Kept independent of Win32 so the edge cases can be regression-tested.
#include <algorithm>
#include <cstddef>

namespace playlistpopup {
constexpr int kRowHeight = 22;
constexpr int kPadding = 9;
constexpr int kWheelRows = 3;
constexpr int kFastWheelRows = 10 * kWheelRows;
constexpr int kTextMargin = 12;    // Same symmetrical inset as the i-popup
constexpr int kColumnGap = 7;     // Clear space between index and filename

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
    return std::max(1, (clientHeight - 2 * kPadding) / kRowHeight);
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
    if (x < kPadding || x >= width - kPadding ||
        y < kPadding || y >= height - kPadding) return -1;
    const int row = (y - kPadding) / kRowHeight;
    if (row >= VisibleRows(height)) return -1;
    const int index = scroll + row;
    return index >= 0 && static_cast<std::size_t>(index) < count ? index : -1;
}
} // namespace playlistpopup
