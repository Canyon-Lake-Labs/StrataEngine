// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <functional>
#include <mutex>
#include <sstream>
#include <format>

namespace strata {

enum class LogLevel : int { Trace = 0, Debug = 1, Info = 2, Warn = 3, Error = 4, Fatal = 5 };

struct LogEntry {
    LogLevel level = LogLevel::Info;
    std::string message;
    std::string timestamp;
    std::string channel;
};

class Log {
public:
    using Sink = std::function<void(const LogEntry&)>;

    static void Initialize(const std::string& logFilePath = "");
    static void Shutdown();
    static void SetLevel(LogLevel level);
    static LogLevel GetLevel();
    static void Write(LogLevel level, std::string_view channel, std::string_view message);
    static int AddSink(Sink sink);
    static void RemoveSink(int id);
    static const std::vector<LogEntry>& History();
    static void ClearHistory();
    static std::string LevelName(LogLevel level);

    template <typename... Args>
    static void WriteF(LogLevel level, std::string_view channel, std::format_string<Args...> fmt, Args&&... args) {
        Write(level, channel, std::format(fmt, std::forward<Args>(args)...));
    }

private:
    static void WriteRaw(const LogEntry& entry);
    static std::mutex s_mutex;
    static LogLevel s_level;
    static std::vector<LogEntry> s_history;
    static std::vector<std::pair<int, Sink>> s_sinks;
    static int s_nextSink;
    static void* s_file;
};

} // namespace strata

#define STRATA_TRACE(...)  ::strata::Log::WriteF(::strata::LogLevel::Trace, "Engine", __VA_ARGS__)
#define STRATA_DEBUG(...)  ::strata::Log::WriteF(::strata::LogLevel::Debug, "Engine", __VA_ARGS__)
#define STRATA_INFO(...)   ::strata::Log::WriteF(::strata::LogLevel::Info, "Engine", __VA_ARGS__)
#define STRATA_WARN(...)   ::strata::Log::WriteF(::strata::LogLevel::Warn, "Engine", __VA_ARGS__)
#define STRATA_ERROR(...)  ::strata::Log::WriteF(::strata::LogLevel::Error, "Engine", __VA_ARGS__)
#define STRATA_FATAL(...)  ::strata::Log::WriteF(::strata::LogLevel::Fatal, "Engine", __VA_ARGS__)

#define STRATA_LOG_CHANNEL(level, channel, ...) ::strata::Log::WriteF(level, channel, __VA_ARGS__)
