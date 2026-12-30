// Portable navigation tests; no Win32/GDI+ needed.
// Compile: c++ -std=c++17 -Wall -Wextra -Werror -Isrc tests/playlist_popup_regression.cpp -o playlist_popup_regression
#include "playlist_popup_model.h"
#include "ui_theme.h"
#include <cmath>
#include <cassert>
#include <cstddef>
#include <iostream>

int main() {
    using namespace playlistpopup;
    // Bright filename ink is deliberately theme-neutral. Verify foreground
    // hierarchy and nominal (pre-window-opacity) contrast on both ends of all
    // eight theme gradients, with normal/hover/current row backgrounds.
    const auto rgb = [](TextRgb c) { return ui_theme::Rgb{c.r,c.g,c.b}; };
    const auto luminance = [](ui_theme::Rgb c) {
        const auto linear = [](int v) {
            const double s = v / 255.0;
            return s <= .04045 ? s / 12.92 : std::pow((s + .055) / 1.055, 2.4);
        };
        return .2126 * linear(c.r) + .7152 * linear(c.g) + .0722 * linear(c.b);
    };
    const auto contrast = [&](ui_theme::Rgb text,ui_theme::Rgb bg) {
        return (luminance(text)+.05)/(luminance(bg)+.05);
    };
    assert(ui_theme::Same(rgb(kFilenameInk),{255,255,255}));
    assert(luminance(rgb(kNumberInk)) < luminance(rgb(kSelectedNumberInk)));
    assert(luminance(rgb(kSelectedNumberInk)) < luminance(rgb(kFilenameInk)));
    double minimumText=100,minimumNumber=100;
    for(int theme=1;theme<=ui_theme::kCount;++theme) {
        for(auto base:{ui_theme::Rgb{65,74,92},ui_theme::Rgb{39,47,67}}) {
            const auto background=ui_theme::Tint(theme,base);
            const auto hover=ui_theme::Blend(background,ui_theme::Tint(theme,{224,232,245}),25,255);
            const auto selected=ui_theme::Blend(background,ui_theme::Tint(theme,{215,229,245}),53,255);
            for(auto bg:{background,hover,selected}) {
                minimumText=std::min(minimumText,contrast(rgb(kFilenameInk),bg));
                minimumNumber=std::min(minimumNumber,contrast(
                    rgb(ui_theme::Same(bg,selected)?kSelectedNumberInk:kNumberInk),bg));
                assert(contrast(rgb(kFilenameInk),bg)>contrast(ui_theme::Tint(theme,{214,222,233}),bg));
                if(theme==1) {
                    const auto actualNumber=rgb(ui_theme::Same(bg,selected)?kSelectedNumberInk:kNumberInk);
                    assert(contrast(actualNumber,bg)>contrast({214,222,233},bg));
                    assert(contrast(rgb(kFilenameInk),bg)>=4.5 && contrast(actualNumber,bg)>=4.5);
                }
            }
        }
    }
    // Some existing light selection colors (particularly Workbench) do not
    // reach 4.5:1 even with white ink. Do not change the theme background or
    // claim a guarantee after the user's layered-window opacity is applied.
    assert(minimumText>=4.0 && minimumNumber>=3.5);
    std::cout<<"Nominal minimum text/number contrast: "<<minimumText<<" / "<<minimumNumber<<" (before layered opacity)\n";
    // Current physical player sizes, compact typography and full row counts.
    assert(VisibleRows(120) == 7);   // 50%, previously 4
    assert(VisibleRows(168) == 9);   // 70%, previously 6
    assert(VisibleRows(240) == 11);  // 100%, previously 10
    assert(MetricsForHeight(120).rowHeight == 15 && MetricsForHeight(120).fontPixels == 11.0f);
    assert(MetricsForHeight(168).rowHeight == 17 && MetricsForHeight(168).fontPixels == 12.5f);
    assert(MetricsForHeight(240).rowHeight == 20 && MetricsForHeight(240).fontPixels == 13.5f);
    assert(VisibleRows(143) == 8);
    assert(VisibleRows(200) == 11);
    assert(VisibleRows(286) == 13);
    assert(MaxScroll(0, 200) == 0);
    assert(MaxScroll(4, 200) == 0);
    assert(MaxScroll(100, 200) == 89);
    assert(ClampScroll(-100, 100, 200) == 0);
    assert(ClampScroll(999, 100, 200) == 89);
    assert(ScrollWheel(35, +1, 100, 200) == 32);
    assert(ScrollWheel(35, -1, 100, 200) == 38);
    assert(ScrollWheel(0, +10, 100, 200) == 0);
    assert(ScrollWheel(89, -10, 100, 200) == 89);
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
    assert(first == 30);
    assert(RowAt(12, RowTop(35 - first, 200) + 1, 300, 200, first, 100) == 35);
    assert(RowAt(kHighlightInset - 1, 50, 300, 200, first, 100) == -1);
    assert(RowAt(300 - kHighlightInset, 50, 300, 200, first, 100) == -1);
    assert(RowAt(12, TopPadding(200) - 1, 300, 200, first, 100) == -1);
    assert(RowAt(12, RowTop(VisibleRows(200), 200), 300, 200, first, 100) == -1);
    assert(RowAt(12, RowTop(7, 200) + 1, 300, 200, first, 100) == first + 7);
    assert(RowAt(12, RowTop(7, 200) + 1, 300, 200, 0, 2) == -1);
    assert(EnsureVisible(0, 50, 100, 200) == 40);
    assert(EnsureVisible(50, 0, 100, 200) == 0);
    assert(EnsureVisible(40, 43, 100, 200) == 40);
    assert(EnsureVisible(0, 0, 0, 200) == 0);
    assert(InitialScroll(4999, 5000, 143) == 4992);
    assert(RowAt(20, RowTop(7, 143) + 1, 300, 143, 4992, 5000) == 4999);

    // Every painted row pixel selects exactly its own entry at all scales.
    // The balanced top/bottom whitespace must never activate any song.
    for (int height : {120, 168, 240}) {
        const int rows = VisibleRows(height);
        const int top = TopPadding(height);
        const int bottom = height - RowTop(rows, height);
        assert(top >= kMinVerticalPadding && bottom >= kMinVerticalPadding);
        assert(bottom == top || bottom == top + 1);
        for (int scroll : {0, 75, MaxScroll(5000, height)}) {
            for (int y = 0; y < height; ++y) {
                const int expected = y >= top && y < RowTop(rows, height)
                    ? scroll + (y - top) / MetricsForHeight(height).rowHeight : -1;
                for (int x : {kHighlightInset, 20, 299 - kHighlightInset}) {
                    assert(RowAt(x, y, 300, height, scroll, 5000) == expected);
                }
                assert(RowAt(kHighlightInset - 1, y, 300, height, scroll, 5000) == -1);
                assert(RowAt(300 - kHighlightInset, y, 300, height, scroll, 5000) == -1);
            }
        }
        // Rows beyond a short playlist remain empty and unclickable.
        for(int r=0;r<rows;++r)
            assert(RowAt(20,RowTop(r,height),300,height,0,2)==(r<2?r:-1));
    }
    // Zoom changes keep an in-view active track visible, never jump away
    // from a deliberate manual scroll, and clamp to the new final page.
    assert(ResizeScroll(50,60,100,240,120)==54);
    assert(ResizeScroll(40,80,100,240,120)==40);
    assert(ResizeScroll(93,99,100,120,240)==89);
    for(int oldHeight:{120,168,240}) for(int newHeight:{120,168,240}) {
        for(size_t count:{size_t{1},size_t{7},size_t{133},size_t{5000}}) {
            for(size_t selected:{size_t{0},count/2,count-1}) {
                int scroll=InitialScroll(selected,count,oldHeight);
                int resized=ResizeScroll(scroll,selected,count,oldHeight,newHeight);
                assert(resized>=0&&resized<=MaxScroll(count,newHeight));
                assert(static_cast<int>(selected)>=resized&&static_cast<int>(selected)<resized+VisibleRows(newHeight));
            }
        }
    }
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
    std::cout << "Playlist popup: 7/9/11 visible rows, pixel hit tests, resize, navigation, aligned columns and content width tests passed\n";
}
