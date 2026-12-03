// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Debugger/profiler logic (no ImGui/GL): perf counters, named timers with history, process memory,
// runtime exception log, and the remote runtime inspection server (HTTP/JSON on loopback).
#pragma once

#include "Core/Json.h"
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace strata {

// Rolling series for frame-time style graphs.
class Series {
public:
    static constexpr int kCap = 240;
    void Push(float v);
    int Count() const { return m_count; }
    float Last() const { return m_count ? m_buf[(m_head + kCap - 1) % kCap] : 0.0f; }
    float Average() const;
    float Max() const;
    float Percentile(float p) const;                 // p in [0,1], over the stored window
    int Copy(float* out, int cap) const;             // oldest first
private:
    float m_buf[kCap] = {};
    int m_head = 0, m_count = 0;
};

// Named per-frame timers ("script:Assets/Scripts/a.lua", "physics", "asset:load"). Add() accumulates
// within a frame; EndFrame() pushes the frame's total into each timer's series and zeroes it.
class PerfTimers {
public:
    void Add(const std::string& name, double ms);
    void EndFrame();
    const std::map<std::string, Series>& All() const { return m_series; }
    const Series* Find(const std::string& name) const;
    // Highest average first, restricted to names starting with `prefix`.
    std::vector<std::pair<std::string, float>> TopByAverage(const std::string& prefix, int n) const;
    void Clear() { m_frame.clear(); m_series.clear(); }
private:
    std::map<std::string, double> m_frame;
    std::map<std::string, Series> m_series;
};

// Renderer/resource counters. The renderer sets the per-frame ones; textures maintain the byte total.
struct PerfCounters {
    int drawCalls = 0;
    int64_t triangles = 0;
    int64_t textureBytes = 0;
    int textureCount = 0;
    int64_t assetLoads = 0;
    double assetLoadMsTotal = 0;
    float gpuMs = -1;                // < 0 = unsupported / not measured
    void BeginFrame() { drawCalls = 0; triangles = 0; }
};
PerfCounters& Perf();
PerfTimers& Timers();

// RAII timer that feeds PerfTimers.
class TimerScope {
public:
    explicit TimerScope(std::string name) : m_name(std::move(name)), m_t0(std::chrono::steady_clock::now()) {}
    ~TimerScope() {
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_t0).count();
        Timers().Add(m_name, ms);
    }
private:
    std::string m_name;
    std::chrono::steady_clock::time_point m_t0;
};

// Resident memory of this process in bytes (0 when unavailable).
uint64_t ProcessMemoryBytes();
std::string FormatBytes(uint64_t bytes);

// Runtime exceptions raised by scripts, newest last, capped.
struct ExceptionRecord {
    std::string source;       // "Crate.update"
    std::string message;
    std::string traceback;
    int count = 1;            // identical consecutive messages are folded
    double time = 0;          // seconds since process start
};
class ExceptionLog {
public:
    void Add(const std::string& source, const std::string& message, const std::string& traceback);
    const std::vector<ExceptionRecord>& All() const { return m_items; }
    void Clear() { m_items.clear(); }
    Json ToJson() const;
private:
    std::vector<ExceptionRecord> m_items;
};
ExceptionLog& Exceptions();

// ---- Remote runtime inspection.
// Routes: /stats /scene /object/<id> /errors /log /watch. The provider returns the JSON body for a
// path ("" = unknown route -> 404). The server only accepts loopback unless `allowRemote` is set.
class DebugServer {
public:
    using Provider = std::function<std::string(const std::string& path)>;
    ~DebugServer() { Stop(); }
    bool Start(int port, Provider p, bool allowRemote = false);   // port 0 = pick a free one
    void Stop();
    void Poll();                                                  // non-blocking; call once per frame
    bool Running() const { return m_fd >= 0; }
    int Port() const { return m_port; }
    int Served() const { return m_served; }
private:
    int m_fd = -1, m_port = 0, m_served = 0;
    Provider m_provider;
};

// Parses the request line of an HTTP request ("GET /x HTTP/1.1") -> path; "" when malformed or not GET.
std::string ParseRequestPath(const std::string& request);
std::string HttpResponse(int status, const std::string& body);

} // namespace strata
