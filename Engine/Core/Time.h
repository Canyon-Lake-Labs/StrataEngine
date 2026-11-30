// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <chrono>
#include <string>

namespace strata {

class Time {
public:
    static void Initialize();
    static void Tick();
    static double Now();
    static float DeltaTime();
    static float UnscaledDeltaTime();
    static double ElapsedTime();
    static uint64_t FrameCount();
    static void SetTimeScale(float scale);
    static float TimeScale();
    static void SetPaused(bool paused);
    static bool Paused();

private:
    static std::chrono::high_resolution_clock::time_point s_start;
    static std::chrono::high_resolution_clock::time_point s_last;
    static float s_delta;
    static float s_unscaledDelta;
    static float s_timeScale;
    static bool s_paused;
    static uint64_t s_frame;
};

} // namespace strata
