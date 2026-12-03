// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/DebugTools.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <psapi.h>
#elif !defined(__EMSCRIPTEN__)
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace strata {

void Series::Push(float v) {
    m_buf[m_head] = v;
    m_head = (m_head + 1) % kCap;
    if (m_count < kCap) ++m_count;
}
float Series::Average() const {
    if (!m_count) return 0;
    double s = 0; for (int i = 0; i < m_count; ++i) s += m_buf[(m_head + kCap - 1 - i) % kCap];
    return (float)(s / m_count);
}
float Series::Max() const {
    float m = 0; for (int i = 0; i < m_count; ++i) m = std::max(m, m_buf[(m_head + kCap - 1 - i) % kCap]);
    return m;
}
int Series::Copy(float* out, int cap) const {
    int n = std::min(cap, m_count);
    for (int i = 0; i < n; ++i) out[i] = m_buf[(m_head + kCap - n + i) % kCap];
    return n;
}
float Series::Percentile(float p) const {
    if (!m_count) return 0;
    std::vector<float> v(m_count);
    Copy(v.data(), m_count);
    std::sort(v.begin(), v.end());
    p = std::clamp(p, 0.0f, 1.0f);
    return v[(size_t)(p * (m_count - 1) + 0.5f)];
}

void PerfTimers::Add(const std::string& name, double ms) { m_frame[name] += ms; }
void PerfTimers::EndFrame() {
    // Timers not hit this frame still get a 0 sample so averages decay.
    for (auto& [n, s] : m_series) if (!m_frame.count(n)) s.Push(0.0f);
    for (auto& [n, ms] : m_frame) m_series[n].Push((float)ms);
    m_frame.clear();
}
const Series* PerfTimers::Find(const std::string& name) const {
    auto it = m_series.find(name);
    return it == m_series.end() ? nullptr : &it->second;
}
std::vector<std::pair<std::string, float>> PerfTimers::TopByAverage(const std::string& prefix, int n) const {
    std::vector<std::pair<std::string, float>> r;
    for (const auto& [name, s] : m_series)
        if (name.compare(0, prefix.size(), prefix) == 0) r.push_back({name, s.Average()});
    std::sort(r.begin(), r.end(), [](auto& a, auto& b) { return a.second > b.second; });
    if ((int)r.size() > n) r.resize(n);
    return r;
}

PerfCounters& Perf() { static PerfCounters p; return p; }
PerfTimers& Timers() { static PerfTimers t; return t; }

uint64_t ProcessMemoryBytes() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) return (uint64_t)pmc.WorkingSetSize;
    return 0;
#elif defined(__linux__)
    std::ifstream f("/proc/self/statm");
    uint64_t total = 0, res = 0;
    if (f >> total >> res) return res * 4096ull;
    return 0;
#else
    return 0;
#endif
}

std::string FormatBytes(uint64_t b) {
    char buf[32];
    if (b >= (1ull << 30)) std::snprintf(buf, sizeof buf, "%.2f GB", b / double(1ull << 30));
    else if (b >= (1ull << 20)) std::snprintf(buf, sizeof buf, "%.1f MB", b / double(1ull << 20));
    else if (b >= 1024) std::snprintf(buf, sizeof buf, "%.1f KB", b / 1024.0);
    else std::snprintf(buf, sizeof buf, "%llu B", (unsigned long long)b);
    return buf;
}

static double NowSeconds() {
    static const auto t0 = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

void ExceptionLog::Add(const std::string& source, const std::string& message, const std::string& traceback) {
    if (!m_items.empty() && m_items.back().source == source && m_items.back().message == message) {
        ++m_items.back().count; m_items.back().time = NowSeconds(); return;
    }
    m_items.push_back({source, message, traceback, 1, NowSeconds()});
    if (m_items.size() > 200) m_items.erase(m_items.begin());
}
Json ExceptionLog::ToJson() const {
    Json a = Json::array();
    for (const auto& e : m_items)
        a.push_back({{"source", e.source}, {"message", e.message}, {"traceback", e.traceback}, {"count", e.count}, {"time", e.time}});
    return a;
}
ExceptionLog& Exceptions() { static ExceptionLog l; return l; }

std::string ParseRequestPath(const std::string& req) {
    if (req.compare(0, 4, "GET ") != 0) return "";
    size_t e = req.find(' ', 4);
    if (e == std::string::npos) return "";
    std::string p = req.substr(4, e - 4);
    if (p.empty() || p[0] != '/') return "";
    size_t q = p.find('?'); if (q != std::string::npos) p.resize(q);
    return p;
}

std::string HttpResponse(int status, const std::string& body) {
    const char* text = status == 200 ? "OK" : status == 404 ? "Not Found" : "Bad Request";
    return "HTTP/1.0 " + std::to_string(status) + " " + text + "\r\nContent-Type: application/json\r\n"
           "Access-Control-Allow-Origin: *\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
}

#if defined(__EMSCRIPTEN__)
bool DebugServer::Start(int, Provider, bool) { return false; }
void DebugServer::Stop() {}
void DebugServer::Poll() {}
#else
namespace {
#ifdef _WIN32
using Sock = SOCKET;
void CloseSock(Sock s) { closesocket(s); }
void SetNonBlocking(Sock s) { u_long m = 1; ioctlsocket(s, FIONBIO, &m); }
#else
using Sock = int;
void CloseSock(Sock s) { ::close(s); }
void SetNonBlocking(Sock s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
#endif
}

bool DebugServer::Start(int port, Provider p, bool allowRemote) {
    Stop();
#ifdef _WIN32
    WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    Sock s = ::socket(AF_INET, SOCK_STREAM, 0);
    if ((long long)s < 0) return false;
    int one = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&one, sizeof one);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(allowRemote ? INADDR_ANY : INADDR_LOOPBACK);
    a.sin_port = htons((unsigned short)port);
    if (::bind(s, (sockaddr*)&a, sizeof a) != 0 || ::listen(s, 8) != 0) { CloseSock(s); return false; }
    socklen_t len = sizeof a;
    getsockname(s, (sockaddr*)&a, &len);
    SetNonBlocking(s);
    m_fd = (int)s; m_port = ntohs(a.sin_port); m_provider = std::move(p);
    return true;
}

void DebugServer::Stop() {
    if (m_fd >= 0) CloseSock((Sock)m_fd);
    m_fd = -1; m_port = 0;
}

void DebugServer::Poll() {
    if (m_fd < 0) return;
    for (int n = 0; n < 4; ++n) {
        Sock c = ::accept((Sock)m_fd, nullptr, nullptr);
        if ((long long)c < 0) return;
        // The client has just connected; give it a moment to send the request line.
        char buf[2048]; int got = 0;
        for (int tries = 0; tries < 50 && got <= 0; ++tries) {
            got = (int)::recv(c, buf, sizeof buf - 1, 0);
            if (got <= 0) {
#ifdef _WIN32
                Sleep(2);
#else
                usleep(2000);
#endif
            }
        }
        std::string resp;
        if (got > 0) {
            buf[got] = 0;
            std::string path = ParseRequestPath(buf);
            if (path.empty()) resp = HttpResponse(400, "{\"error\":\"bad request\"}");
            else {
                std::string body = m_provider ? m_provider(path) : "";
                resp = body.empty() ? HttpResponse(404, "{\"error\":\"unknown route\"}") : HttpResponse(200, body);
            }
            ::send(c, resp.data(), (int)resp.size(), 0);
            ++m_served;
        }
        CloseSock(c);
    }
}
#endif

} // namespace strata
