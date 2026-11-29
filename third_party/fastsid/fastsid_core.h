#pragma once
// Standalone adapter for the VICE FastSID synthesis core (GPL-2.0-or-later).
struct FastSidCore;
struct FastSidFrame { int voices[3]; bool active; };
FastSidCore* FastSidCreate();
void FastSidDestroy(FastSidCore*) noexcept;
void FastSidReset(FastSidCore*, unsigned clock, unsigned rate, bool model8580) noexcept;
void FastSidAdvance(FastSidCore*, unsigned cycles) noexcept;
void FastSidWrite(FastSidCore*, unsigned reg, unsigned value) noexcept;
unsigned FastSidRead(FastSidCore*, unsigned reg) noexcept;
FastSidFrame FastSidSample(FastSidCore*) noexcept;
