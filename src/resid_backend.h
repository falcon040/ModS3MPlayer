#pragma once
#include <memory>
#include "../sid/resid_hooks.h"

// Attaches a reSID mono reference and optional stereo filter paths to the current SID worker for this lifetime.
// The legacy 6510/PSID scheduler remains responsible for INIT and PLAY calls.
class ResidPlayback final {
public:
    explicit ResidPlayback(bool model8580, bool stereo = true);
    ~ResidPlayback();
    ResidPlayback(const ResidPlayback&) = delete;
    ResidPlayback& operator=(const ResidPlayback&) = delete;
private:
    std::unique_ptr<ResidHooks> chip_;
    ResidHooks* previous_ = nullptr;
};
