// Portable navigation tests; no Win32/GDI+ needed.
// Compile: c++ -std=c++17 -Wall -Wextra -Werror -Isrc tests/playlist_popup_regression.cpp -o playlist_popup_regression
#include "playlist_popup_model.h"
#include <cassert>
#include <cstddef>
#include <iostream>

int main() {
    using namespace playlistpopup;
    // Same number of physical pixels high as the player at each scale.
    assert(VisibleRows(143) == 5);  // 50%
    assert(VisibleRows(200) == 8);  // 70%
    assert(VisibleRows(286) == 12); // 100%
    assert(MaxScroll(0, 200) == 0);
    assert(MaxScroll(4, 200) == 0);
    assert(MaxScroll(100, 200) == 92);
    assert(ClampScroll(-100, 100, 200) == 0);
    assert(ClampScroll(999, 100, 200) == 92);
    assert(ScrollWheel(35, +1, 100, 200) == 32);
    assert(ScrollWheel(35, -1, 100, 200) == 38);
    assert(ScrollWheel(0, +10, 100, 200) == 0);
    assert(ScrollWheel(92, -10, 100, 200) == 92);
    // Right-button wheel mode: exactly ten times the normal step, in either
    // direction. Returning to normal does not retain a fast-mode latch.
    assert(ScrollWheel(100, +1, 5000, 168, true) == 70);
    assert(ScrollWheel(100, -1, 5000, 168, true) == 130);
    assert(ScrollWheel(100, -3, 5000, 168, true) == 190);
    assert(ScrollWheel(130, +1, 5000, 168, false) == 127);
    for (int height : {120, 168, 240}) {
        assert(ScrollWheel(2, +1, 5000, height, true) == 0);
        assert(ScrollWheel(4990, -10, 5000, height, true) == MaxScroll(5000, height));
        assert(ScrollWheel(0, -1, 0, height, true) == 0);
        assert(ScrollWheel(0, -1, 2, height, true) == 0);
    }
    int remainder = 0;
    assert(WheelNotches(30, remainder) == 0 && remainder == 30);
    assert(WheelNotches(90, remainder) == 1 && remainder == 0);
    assert(WheelNotches(-300, remainder) == -2 && remainder == -60);
    assert(WheelNotches(60, remainder) == 0 && remainder == 0);
    assert(WheelNotches(-120, remainder) == -1 && remainder == 0);
    const int first = InitialScroll(35, 100, 200);
    assert(first == 31);
    assert(RowAt(12, kPadding + (35 - first) * kRowHeight + 1, 300, 200,
                 first, 100) == 35);
    assert(RowAt(kPadding - 1, 50, 300, 200, first, 100) == -1);
    assert(RowAt(300 - kPadding, 50, 300, 200, first, 100) == -1);
    assert(RowAt(12, kPadding - 1, 300, 200, first, 100) == -1);
    assert(RowAt(12, 200 - kPadding, 300, 200, first, 100) == -1);
    assert(RowAt(12, kPadding + 7 * kRowHeight + 1, 300, 200, first, 100) == first + 7);
    assert(RowAt(12, kPadding + 7 * kRowHeight + 1, 300, 200, 0, 2) == -1);
    assert(EnsureVisible(0, 50, 100, 200) == 43);
    assert(EnsureVisible(50, 0, 100, 200) == 0);
    assert(EnsureVisible(40, 43, 100, 200) == 40);
    assert(EnsureVisible(0, 0, 0, 200) == 0);
    // Maximum supported playlist length and latest entry.
    assert(InitialScroll(4999, 5000, 143) == 4995);
    assert(RowAt(20, kPadding + 4 * kRowHeight + 1,
                 300, 143, 4995, 5000) == 4999);
    // Regression: numbers of different widths must never affect the left
    // edge of the filename. Only the longest number of the whole playlist
    // determines the one shared column boundary.
    for (int width : {240, 308, 370}) {
        for (int numberTextPixels : {12, 20, 28, 38}) {
            const auto columns = CalculateTextColumns(width, numberTextPixels);
            assert(columns.numberLeft == kTextMargin);
            assert(columns.filenameLeft == columns.numberLeft + columns.numberWidth + kColumnGap);
            assert(columns.filenameWidth == width - kTextMargin - columns.filenameLeft);
            assert(columns.filenameWidth > 0);
            for (int index : {1, 9, 10, 99, 100, 999, 1000, 5000}) {
                (void)index; // All rows use these identical precomputed columns.
                assert(CalculateTextColumns(width, numberTextPixels).filenameLeft == columns.filenameLeft);
            }
        }
    }
    // New compact main-window sizes and content-based popup width.
    assert(VisibleRows(120) == 4);
    assert(VisibleRows(168) == 6);
    assert(VisibleRows(240) == 10);
    for (int numberPixels : {12, 20, 38}) {
        for (int filenamePixels : {1, 45, 90, 220, 700}) {
            const int width = ContentWidth(numberPixels, filenamePixels);
            const auto c = CalculateTextColumns(width, numberPixels);
            assert(c.filenameWidth == filenamePixels);
            assert(width - (c.filenameLeft + filenamePixels) == kTextMargin);
            assert(FitWidth(width, width + 100) == width);
            assert(FitWidth(width, width - 1) == width - 1);
        }
    }
    assert(ContentWidth(12, 45) < 240); // no old artificial minimum
    assert(ContentWidth(38, 700) > 370); // no old artificial maximum
    assert(ContentWidth(28, 100) < ContentWidth(28, 180));
    assert(FitWidth(300, 0) == 300); // preserve right-side policy
    std::cout << "Playlist popup: navigation, aligned columns and content width tests passed\n";
}
