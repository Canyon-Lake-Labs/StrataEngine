// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/Log.h"
#include <cstdio>
#include <chrono>
#include <ctime>
#include <filesystem>

namespace strata {

std::mutex Log::s_mutex;
LogLevel Log::s_level = LogLevel::Trace;
std::vector<LogEntry> Log::s_history;
std::vector<std::pair<int, Log::Sink>> Log::s_sinks;
int Log::s_nextSink = 1;
void* Log::s_file = nullptr;

static std::string TimeStamp() {
    auto now = std::chrono::system_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%03d", tm.tm_hour, tm.tm_min, tm.tm_sec, (int)ms.count());
    return buf;
}

void Log::Initialize(const std::string& logFilePath) {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_level = LogLevel::Trace;
    if (!logFilePath.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(logFilePath).parent_path(), ec);
        s_file = std::fopen(logFilePath.c_str(), "w");
    }
}

void Log::Shutdown() {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_file) { std::fclose((FILE*)s_file); s_file = nullptr; }
    s_sinks.clear();
}

void Log::SetLevel(LogLevel level) { s_level = level; }
LogLevel Log::GetLevel() { return s_level; }

std::string Log::LevelName(LogLevel level) {
    switch (level) {
        case LogLevel::Trace: return "TRACE";
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info: return "INFO";
        case LogLevel::Warn: return "WARN";
        case LogLevel::Error: return "ERROR";
        case LogLevel::Fatal: return "FATAL";
    }
    return "INFO";
}

void Log::Write(LogLevel level, std::string_view channel, std::string_view message) {
    if ((int)level < (int)s_level) return;
    LogEntry entry;
    entry.level = level;
    entry.message = std::string(message);
    entry.channel = std::string(channel);
    entry.timestamp = TimeStamp();
    WriteRaw(entry);
}

void Log::WriteRaw(const LogEntry& entry) {
    std::vector<Sink> sinks;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_history.push_back(entry);
        if (s_history.size() > 4000) s_history.erase(s_history.begin(), s_history.begin() + 1000);
        for (auto& [id, sink] : s_sinks) sinks.push_back(sink);
        if (s_file) {
            std::string line = std::format("[{}][{}][{}] {}\n", entry.timestamp, LevelName(entry.level), entry.channel, entry.message);
            std::fwrite(line.data(), 1, line.size(), (FILE*)s_file);
            std::fflush((FILE*)s_file);
        }
    }
    static const char* colors[] = {"\033[90m", "\033[37m", "\033[36m", "\033[33m", "\033[31m", "\033[31;1m"};
    std::fprintf(entry.level >= LogLevel::Warn ? stderr : stdout, "%s[%s][%s]\033[0m %s\n",
                 colors[(int)entry.level], LevelName(entry.level).c_str(), entry.channel.c_str(),
                 entry.message.c_str());
    for (auto& sink : sinks) {
        if (sink) sink(entry);
    }
}

int Log::AddSink(Sink sink) {
    std::lock_guard<std::mutex> lock(s_mutex);
    int id = s_nextSink++;
    s_sinks.emplace_back(id, std::move(sink));
    return id;
}

void Log::RemoveSink(int id) {
    std::lock_guard<std::mutex> lock(s_mutex);
    for (auto it = s_sinks.begin(); it != s_sinks.end(); ++it) {
        if (it->first == id) { s_sinks.erase(it); return; }
    }
}

const std::vector<LogEntry>& Log::History() { return s_history; }

void Log::ClearHistory() {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_history.clear();
}

} // namespace strata
