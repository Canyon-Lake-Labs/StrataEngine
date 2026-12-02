// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/EditorProfiler.h"

namespace strata {

const char* ProfilePhaseName(int phase) {
    static const char* names[PhaseCount] = {"Runtime update", "Viewport", "Panels", "ImGui render", "Frame total"};
    return phase >= 0 && phase < PhaseCount ? names[phase] : "?";
}

void FrameProfiler::Record(int phase, float ms) {
    if (phase >= 0 && phase < PhaseTotal && ms > 0.0f) m_cur[phase] += ms;
}

void FrameProfiler::EndFrame() {
    float total = 0.0f;
    for (int i = 0; i < PhaseTotal; ++i) total += m_cur[i];
    m_cur[PhaseTotal] = total;
    size_t slot = m_count % kHistory;
    for (int i = 0; i < PhaseCount; ++i) { m_hist[i][slot] = m_cur[i]; m_cur[i] = 0.0f; }
    ++m_count;
}

float FrameProfiler::Last(int phase) const {
    if (m_count == 0 || phase < 0 || phase >= PhaseCount) return 0.0f;
    return m_hist[phase][(m_count - 1) % kHistory];
}

float FrameProfiler::Average(int phase) const {
    size_t n = Frames();
    if (n == 0 || phase < 0 || phase >= PhaseCount) return 0.0f;
    float s = 0.0f;
    for (size_t i = 0; i < n; ++i) s += m_hist[phase][i];
    return s / (float)n;
}

float FrameProfiler::Max(int phase) const {
    size_t n = Frames();
    if (phase < 0 || phase >= PhaseCount) return 0.0f;
    float m = 0.0f;
    for (size_t i = 0; i < n; ++i) if (m_hist[phase][i] > m) m = m_hist[phase][i];
    return m;
}

size_t FrameProfiler::Copy(int phase, float* out, size_t cap) const {
    size_t n = Frames();
    if (n > cap) n = cap;
    if (phase < 0 || phase >= PhaseCount) return 0;
    for (size_t i = 0; i < n; ++i) out[i] = m_hist[phase][(m_count - n + i) % kHistory];
    return n;
}

} // namespace strata
