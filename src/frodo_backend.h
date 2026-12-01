#pragma once
#include <memory>
#include "../sid/resid_hooks.h"
// Shares the existing PSID/6510 scheduler, not the reSID synthesis core (Frodo 4.5).
class FrodoPlayback final {
public:
    explicit FrodoPlayback(bool model8580, const std::atomic_bool* cancel=nullptr);
    ~FrodoPlayback();
    FrodoPlayback(const FrodoPlayback&) = delete;
    FrodoPlayback& operator=(const FrodoPlayback&) = delete;
    bool Failed() const noexcept { return guard_.failed; }
private:
    ResidExecutionGuard guard_;
    ResidExecutionGuard* previousGuard_ = nullptr;
    std::unique_ptr<ResidHooks> chip_;
    ResidHooks* previous_ = nullptr;
};
