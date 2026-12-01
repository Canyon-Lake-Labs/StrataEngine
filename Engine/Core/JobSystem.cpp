// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/JobSystem.h"
#include "Core/Log.h"

namespace strata {

JobSystem& JobSystem::Get() {
    static JobSystem instance;
    return instance;
}

void JobSystem::Initialize(uint32_t threadCount) {
    if (m_running) return;
    m_running = true;
#ifdef __EMSCRIPTEN__
    m_threadCount = 0;   // no worker threads on the web build; jobs run inline in Submit()
    return;
#endif
    if (threadCount == 0) {
        threadCount = std::max(1u, std::thread::hardware_concurrency() - 1);
    }
    m_threadCount = threadCount;
    for (uint32_t i = 0; i < threadCount; ++i) {
        m_workers.emplace_back([this] { Worker(); });
    }
    STRATA_INFO("Job system started with {} worker threads", threadCount);
}

void JobSystem::Shutdown() {
    if (!m_running) return;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_running = false;
    }
    m_cv.notify_all();
    for (auto& t : m_workers) if (t.joinable()) t.join();
    m_workers.clear();
    m_threadCount = 0;
}

std::future<void> JobSystem::Submit(std::function<void()> job) {
    auto task = std::make_shared<std::packaged_task<void()>>(std::move(job));
    auto fut = task->get_future();
#ifdef __EMSCRIPTEN__
    (*task)();
    return fut;
#endif
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_jobs.push([task] { (*task)(); });
        ++m_pending;
    }
    m_cv.notify_one();
    return fut;
}

void JobSystem::Worker() {
    for (;;) {
        std::function<void()> job;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [this] { return !m_running || !m_jobs.empty(); });
            if (!m_running && m_jobs.empty()) return;
            job = std::move(m_jobs.front());
            m_jobs.pop();
        }
        try { job(); }
        catch (const std::exception& e) { STRATA_ERROR("Job failed: {}", e.what()); }
        --m_pending;
    }
}

void JobSystem::ParallelFor(size_t count, const std::function<void(size_t, size_t)>& fn) {
    if (count == 0) return;
    uint32_t threads = m_threadCount ? m_threadCount : 1;
    if (count <= threads * 2) { fn(0, count); return; }
    std::vector<std::future<void>> futures;
    size_t chunk = (count + threads - 1) / threads;
    for (size_t start = 0; start < count; start += chunk) {
        size_t end = std::min(count, start + chunk);
        futures.push_back(Submit([=] { fn(start, end); }));
    }
    for (auto& f : futures) f.wait();
}

void JobSystem::WaitIdle() {
    for (;;) {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_jobs.empty()) return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

} // namespace strata
