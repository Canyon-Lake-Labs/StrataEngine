// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <filesystem>
#include <functional>

namespace strata::fs {

using Path = std::filesystem::path;

bool Exists(const Path& p);
bool IsDirectory(const Path& p);
bool IsFile(const Path& p);
bool CreateDirectories(const Path& p);
bool Remove(const Path& p);
bool RemoveRecursive(const Path& p);
bool Copy(const Path& from, const Path& to);
bool Move(const Path& from, const Path& to);

std::string ReadText(const Path& p);
bool WriteText(const Path& p, const std::string& text);
std::vector<uint8_t> ReadBinary(const Path& p);
bool WriteBinary(const Path& p, const void* data, size_t size);

std::string Extension(const Path& p);          // lowercase, no dot
std::string Stem(const Path& p);
std::string FileName(const Path& p);
Path Join(const Path& a, const Path& b);
std::string Relative(const Path& path, const Path& base);
std::string NormalizeSlashes(const std::string& s);
Path Absolute(const Path& p);

struct DirEntry {
    Path path;
    std::string name;
    bool isDirectory = false;
    uint64_t size = 0;
    int64_t modified = 0;
};
std::vector<DirEntry> ListDirectory(const Path& dir, bool recursive = false);

int64_t LastModified(const Path& p);
bool SetExecutable(const Path& p);

Path ExecutableDirectory();
Path UserDataDirectory(const std::string& appName = "StrataEngine");
Path CurrentWorkingDirectory();
std::string TimestampForFile();

// Simple polling file watcher: call Poll() each frame; returns changed paths.
class FileWatcher {
public:
    void Watch(const Path& file);
    void Unwatch(const Path& file);
    std::vector<Path> Poll();
private:
    struct Item { Path path; int64_t mtime = 0; };
    std::vector<Item> m_items;
};

} // namespace strata::fs
