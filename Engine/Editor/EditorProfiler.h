// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <array>
#include <chrono>
#include <cstddef>

namespace strata {

// CPU time spent in each phase of one editor frame (swap/vsync wait is not included).
enum ProfilePhase { PhaseRuntime = 0, PhaseViewport, PhasePanels, PhaseRender, PhaseTotal, PhaseCount };

const char* ProfilePhaseName(int phase);

class FrameProfiler {
public:
    static constexpr size_t kHistory = 240;

    void Record(int phase, float ms);            // accumulates within the current frame
    void EndFrame();                             // commits the frame (Total = sum of the other phases)
    float Last(int phase) const;
    float Average(int phase) const;              // over the stored history
    float Max(int phase) const;
    size_t Frames() const { return m_count < kHistory ? m_count : kHistory; }
    // Oldest-to-newest copy of one phase, for plotting.
    size_t Copy(int phase, float* out, size_t cap) const;

private:
    std::array<std::array<float, kHistory>, PhaseCount> m_hist{};
    std::array<float, PhaseCount> m_cur{};
    size_t m_count = 0;   // total frames ever committed
};

// Adds the wall time of its scope to one phase.
class ProfileScope {
public:
    ProfileScope(FrameProfiler& p, int phase) : m_p(p), m_phase(phase), m_t0(std::chrono::steady_clock::now()) {}
    ~ProfileScope() {
        m_p.Record(m_phase, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - m_t0).count());
    }
private:
    FrameProfiler& m_p;
    int m_phase;
    std::chrono::steady_clock::time_point m_t0;
};

} // namespace strata
