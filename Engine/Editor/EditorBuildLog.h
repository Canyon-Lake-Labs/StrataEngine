// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <chrono>
#include <mutex>
#include <string>
#include <vector>

namespace strata {

struct BuildLogLine { int level = 2; std::string text; };

// Lines logged while an export / compile / build-and-run is in progress. Thread-safe: log sinks
// may fire from job threads.
class BuildLog {
public:
    static constexpr size_t kMaxLines = 2000;

    // Starts a session and returns true when this call owns it; a nested Begin (Build & Run ->
    // Export) returns false and joins the outer session.
    bool Begin(const std::string& title);
    void End();                                    // owner only: stamps the duration
    void Add(int level, const std::string& text);
    bool Active() const;
    bool Failed() const;                           // any error-level line in the last session
    std::string Title() const;
    double Seconds() const;                        // duration (running sessions: elapsed so far)
    std::vector<BuildLogLine> Lines() const;
    void Clear();

private:
    mutable std::mutex m_mutex;
    std::vector<BuildLogLine> m_lines;
    std::string m_title;
    bool m_active = false;
    bool m_failed = false;
    std::chrono::steady_clock::time_point m_t0{}, m_t1{};
};

} // namespace strata
