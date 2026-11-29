#pragma once
#include <memory>
#include "../sid/resid_hooks.h"
// Shares the existing PSID/6510 scheduler, not the reSID synthesis core.
class FastSidPlayback final {
public:
    explicit FastSidPlayback(bool model8580);
    ~FastSidPlayback();
    FastSidPlayback(const FastSidPlayback&) = delete;
    FastSidPlayback& operator=(const FastSidPlayback&) = delete;
private:
    std::unique_ptr<ResidHooks> chip_;
    ResidHooks* previous_ = nullptr;
};
