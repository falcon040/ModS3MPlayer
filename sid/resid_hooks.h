#pragma once
#include <cstdint>
#include <atomic>

// Optional chip backend for the legacy PSID/DAT CPU and replay scheduler.
// A null hook leaves Sidplay on its original audio path. Thread-local because
// only the playback worker may own the legacy (global-state) emulator.
struct ResidHooks {
    virtual ~ResidHooks() = default;
    virtual void configure(unsigned clock, unsigned rate) noexcept = 0;
    virtual void reset() noexcept = 0;
    virtual void beginReplay() noexcept = 0;
    virtual void endReplay() noexcept = 0;
    virtual void cpuStep(unsigned cycles) noexcept = 0;
    virtual void write(unsigned reg, unsigned value) noexcept = 0;
    virtual unsigned read(unsigned reg) noexcept = 0;
    virtual void* render(void* buffer, unsigned frames) noexcept = 0;
    virtual bool hasSignal() const noexcept = 0;
};
inline thread_local ResidHooks* gResidHooks = nullptr;
// The original scheduler uses a PCM16 pointer to count frames. Optional
// normalized float capture is indexed by that same pointer (also on retries).
struct ResidFloatCapture { int16_t* base=nullptr; float* samples=nullptr; unsigned count=0; };
inline thread_local ResidFloatCapture gResidFloatCapture;


// Optional per-invocation 6510 instruction budget. Only Frodo opts in;
// existing legacy SID backends retain their historical timing/behavior.
struct ResidExecutionGuard { bool failed=false; const std::atomic_bool* cancel=nullptr; };
inline thread_local ResidExecutionGuard* gResidExecutionGuard=nullptr;

// Latch cancellation so every scheduler layer sees the same stop.
inline bool SidExecutionStopped() noexcept {
    auto* guard = gResidExecutionGuard;
    if (!guard) return false;
    if (guard->cancel && guard->cancel->load(std::memory_order_relaxed)) guard->failed = true;
    return guard->failed;
}
