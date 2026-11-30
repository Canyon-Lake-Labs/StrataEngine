// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <vector>
#include <functional>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <atomic>
#include <future>
#include <memory>

namespace strata {

// Small fixed-size thread pool used by asset importing and background work.
class JobSystem {
public:
    static JobSystem& Get();

    void Initialize(uint32_t threadCount = 0);
    void Shutdown();

    std::future<void> Submit(std::function<void()> job);
    void ParallelFor(size_t count, const std::function<void(size_t, size_t)>& fn);
    void WaitIdle();
    uint32_t ThreadCount() const { return m_threadCount; }
    size_t PendingJobs() const { return m_pending.load(); }

private:
    JobSystem() = default;
    void Worker();

    std::vector<std::thread> m_workers;
    std::queue<std::function<void()>> m_jobs;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::atomic<size_t> m_pending{0};
    std::atomic<bool> m_running{false};
    uint32_t m_threadCount = 0;
};

} // namespace strata
