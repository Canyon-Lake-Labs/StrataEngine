// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/EditorBuildLog.h"

namespace strata {

bool BuildLog::Begin(const std::string& title) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_active) return false;
    m_active = true;
    m_failed = false;
    m_lines.clear();
    m_title = title;
    m_t0 = m_t1 = std::chrono::steady_clock::now();
    return true;
}

void BuildLog::End() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_active) return;
    m_active = false;
    m_t1 = std::chrono::steady_clock::now();
}

void BuildLog::Add(int level, const std::string& text) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_active) return;
    if (level >= 4) m_failed = true;
    if (m_lines.size() >= kMaxLines) m_lines.erase(m_lines.begin());
    m_lines.push_back({level, text});
}

bool BuildLog::Active() const { std::lock_guard<std::mutex> l(m_mutex); return m_active; }
bool BuildLog::Failed() const { std::lock_guard<std::mutex> l(m_mutex); return m_failed; }
std::string BuildLog::Title() const { std::lock_guard<std::mutex> l(m_mutex); return m_title; }

double BuildLog::Seconds() const {
    std::lock_guard<std::mutex> l(m_mutex);
    auto end = m_active ? std::chrono::steady_clock::now() : m_t1;
    return std::chrono::duration<double>(end - m_t0).count();
}

std::vector<BuildLogLine> BuildLog::Lines() const { std::lock_guard<std::mutex> l(m_mutex); return m_lines; }

void BuildLog::Clear() {
    std::lock_guard<std::mutex> l(m_mutex);
    if (m_active) return;
    m_lines.clear();
    m_title.clear();
    m_failed = false;
}

} // namespace strata
