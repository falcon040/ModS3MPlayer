#pragma once
#include <cstddef>

// UI-thread state only. A manual Previous request must keep its direction
// across asynchronous decoder failures, but never retry a whole list forever.
namespace playlistnav {
inline std::size_t PreviousIndex(std::size_t index, std::size_t count) noexcept {
    return count == 0 ? 0 : (index == 0 ? count - 1 : index - 1);
}

enum class FinishAction { Stop, Repeat, Advance, RetryPrevious };

class Navigation {
    std::size_t reverseRemaining_ = 0;
public:
    void Reset() noexcept { reverseRemaining_ = 0; }
    void ManualStep(std::size_t& index, std::size_t count, int direction) noexcept {
        Reset();
        if (count == 0 || index >= count) return;
        if (direction < 0) {
            index = PreviousIndex(index, count);
            reverseRemaining_ = count; // includes the first candidate
        } else {
            index = (index + 1) % count;
        }
    }

    // Called only for the current worker, after cancellation/restart requests
    // have been handled by the UI. Successful natural ends always restore
    // normal forward playback (or repeat-one). No failed track is removed.
    FinishAction Finished(std::size_t& index, std::size_t count,
                          bool stopped, bool succeeded, bool repeat) noexcept {
        if (stopped || count == 0 || index >= count) {
            Reset();
            return FinishAction::Stop;
        }
        if (!succeeded && reverseRemaining_ != 0) {
            if (--reverseRemaining_ == 0) return FinishAction::Stop;
            index = PreviousIndex(index, count);
            return FinishAction::RetryPrevious;
        }
        Reset();
        if (succeeded && repeat) return FinishAction::Repeat;
        if (index + 1 < count) {
            ++index;
            return FinishAction::Advance;
        }
        return FinishAction::Stop;
    }
};
} // namespace playlistnav
