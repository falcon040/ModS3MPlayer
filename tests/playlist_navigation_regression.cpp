// Portable regression of the exact completion/step model used by main.cpp.
// g++ -std=c++17 -Wall -Wextra -Werror -Isrc tests/playlist_navigation_regression.cpp -o playlist_navigation_regression
#include "playlist_navigation.h"
#include <cassert>
#include <iostream>
using namespace playlistnav;
int main() {
    Navigation nav;
    std::size_t index = 4;
    nav.ManualStep(index, 5, -1);
    assert(index == 3);
    assert(nav.Finished(index, 5, false, false, false) == FinishAction::RetryPrevious && index == 2);
    assert(nav.Finished(index, 5, false, false, true) == FinishAction::RetryPrevious && index == 1);
    assert(nav.Finished(index, 5, false, true, false) == FinishAction::Advance && index == 2);
    // Natural progression now skips failures forward as before.
    assert(nav.Finished(index, 5, false, false, false) == FinishAction::Advance && index == 3);
    // One successful candidate must restore repeat-one, too.
    nav.ManualStep(index, 5, -1);
    assert(nav.Finished(index, 5, false, true, true) == FinishAction::Repeat && index == 2);
    assert(nav.Finished(index, 5, false, false, true) == FinishAction::Advance && index == 3);
    // Previous wraps at the start, preserving the existing manual behavior.
    index = 1;
    nav.ManualStep(index, 5, -1);
    assert(index == 0);
    assert(nav.Finished(index, 5, false, false, false) == FinishAction::RetryPrevious && index == 4);
    // Forward request supersedes an ongoing reverse search.
    nav.ManualStep(index, 5, 1);
    assert(index == 0);
    assert(nav.Finished(index, 5, false, false, false) == FinishAction::Advance && index == 1);
    // Stop, playlist replacement, explicit selection, codec change reset direction.
    nav.ManualStep(index, 5, -1);
    assert(nav.Finished(index, 5, true, false, false) == FinishAction::Stop && index == 0);
    assert(nav.Finished(index, 5, false, false, false) == FinishAction::Advance && index == 1);
    nav.ManualStep(index, 5, -1);
    nav.Reset();
    assert(nav.Finished(index, 5, false, false, false) == FinishAction::Advance && index == 1);
    // Single invalid entry, every entry invalid, and the full 5000-entry limit.
    for (std::size_t count : {1u, 2u, 5u, 5000u}) {
        for (std::size_t origin : {std::size_t{0}, count - 1}) {
            index = origin;
            nav.ManualStep(index, count, -1);
            for (std::size_t attempted = 1; attempted <= count; ++attempted) {
                assert(index == (origin + count - (attempted % count)) % count);
                const auto result = nav.Finished(index, count, false, false, true);
                assert(result == (attempted == count ? FinishAction::Stop : FinishAction::RetryPrevious));
            }
            assert(index == origin);
        }
    }
    index = 0;
    nav.ManualStep(index, 0, -1);
    assert(nav.Finished(index, 0, false, false, false) == FinishAction::Stop);
    index = 4;
    assert(nav.Finished(index, 5, false, true, false) == FinishAction::Stop);
    std::cout << "Playlist navigation: all assertions passed (reverse skips, wrap, repeat, stop, reset, forward, empty, 5000 entries)\n";
}
