// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/Time.h"
#include <algorithm>

namespace strata {

std::chrono::high_resolution_clock::time_point Time::s_start = std::chrono::high_resolution_clock::now();
std::chrono::high_resolution_clock::time_point Time::s_last = std::chrono::high_resolution_clock::now();
float Time::s_delta = 0;
float Time::s_unscaledDelta = 0;
float Time::s_timeScale = 1.0f;
bool Time::s_paused = false;
uint64_t Time::s_frame = 0;

void Time::Initialize() {
    s_start = std::chrono::high_resolution_clock::now();
    s_last = s_start;
    s_delta = s_unscaledDelta = 0;
    s_timeScale = 1.0f;
    s_paused = false;
    s_frame = 0;
}

void Time::Tick() {
    auto now = std::chrono::high_resolution_clock::now();
    s_unscaledDelta = std::chrono::duration<float>(now - s_last).count();
    s_unscaledDelta = std::clamp(s_unscaledDelta, 0.0f, 0.25f);
    s_last = now;
    s_delta = s_paused ? 0.0f : s_unscaledDelta * s_timeScale;
    ++s_frame;
}

double Time::Now() {
    return std::chrono::duration<double>(std::chrono::high_resolution_clock::now() - s_start).count();
}
float Time::DeltaTime() { return s_delta; }
float Time::UnscaledDeltaTime() { return s_unscaledDelta; }
double Time::ElapsedTime() { return std::chrono::duration<double>(std::chrono::high_resolution_clock::now() - s_start).count(); }
uint64_t Time::FrameCount() { return s_frame; }
void Time::SetTimeScale(float scale) { s_timeScale = std::max(0.0f, scale); }
float Time::TimeScale() { return s_timeScale; }
void Time::SetPaused(bool paused) { s_paused = paused; }
bool Time::Paused() { return s_paused; }

} // namespace strata
