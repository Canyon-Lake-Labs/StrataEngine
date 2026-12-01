// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/FileSystem.h"
#include "Core/Pak.h"
#include <fstream>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <cstring>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#else
#include <unistd.h>
#include <limits.h>
#include <sys/stat.h>
#include <pwd.h>
extern char** environ;
#endif

namespace strata::fs {

namespace {
Path g_pakRoot;
std::shared_ptr<Pak> g_pak;

// Pak entry name for `p` when it lies under the mounted root; empty otherwise.
std::string PakKey(const Path& p) {
    if (!g_pak) return {};
    Path rel = Absolute(p).lexically_normal().lexically_relative(g_pakRoot);
    if (rel.empty() || *rel.begin() == "..") return {};
    return rel.generic_string();
}
bool DiskFile(const Path& p) { std::error_code ec; return std::filesystem::is_regular_file(p, ec); }
}

void MountPak(const Path& root, std::shared_ptr<Pak> pak) { g_pakRoot = Absolute(root).lexically_normal(); g_pak = std::move(pak); }
void UnmountPak() { g_pak.reset(); g_pakRoot.clear(); }
bool IsPakMounted() { return g_pak != nullptr; }

bool Exists(const Path& p) {
    std::error_code ec;
    if (std::filesystem::exists(p, ec)) return true;
    std::string k = PakKey(p);
    return !k.empty() && g_pak->Has(k);
}
bool IsDirectory(const Path& p) { std::error_code ec; return std::filesystem::is_directory(p, ec); }
bool IsFile(const Path& p) {
    if (DiskFile(p)) return true;
    std::string k = PakKey(p);
    return !k.empty() && g_pak->Has(k);
}
bool CreateDirectories(const Path& p) { std::error_code ec; std::filesystem::create_directories(p, ec); return !ec; }
bool Remove(const Path& p) { std::error_code ec; return std::filesystem::remove(p, ec); }
bool RemoveRecursive(const Path& p) { std::error_code ec; std::filesystem::remove_all(p, ec); return !ec; }
bool Copy(const Path& from, const Path& to) {
    std::error_code ec;
    std::filesystem::copy(from, to, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
    return !ec;
}
bool Move(const Path& from, const Path& to) {
    std::error_code ec;
    std::filesystem::rename(from, to, ec);
    if (ec) { ec.clear(); std::filesystem::copy(from, to, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec); if (!ec) std::filesystem::remove_all(from, ec); }
    return !ec;
}

std::string ReadText(const Path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) {
        std::string k = PakKey(p);
        std::vector<uint8_t> d;
        if (!k.empty() && g_pak->Read(k, d)) return std::string(d.begin(), d.end());
        return {};
    }
    std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return s;
}

bool WriteText(const Path& p, const std::string& text) {
    CreateDirectories(p.parent_path());
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(text.data(), (std::streamsize)text.size());
    return f.good();
}

std::vector<uint8_t> ReadBinary(const Path& p) {
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    if (!f) {
        std::string k = PakKey(p);
        std::vector<uint8_t> d;
        if (!k.empty() && g_pak->Read(k, d)) return d;
        return {};
    }
    auto size = f.tellg();
    if (size <= 0) return {};
    std::vector<uint8_t> data((size_t)size);
    f.seekg(0);
    f.read((char*)data.data(), size);
    return data;
}

bool WriteBinary(const Path& p, const void* data, size_t size) {
    CreateDirectories(p.parent_path());
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write((const char*)data, (std::streamsize)size);
    return f.good();
}

std::string Extension(const Path& p) {
    std::string e = p.extension().string();
    if (!e.empty() && e[0] == '.') e.erase(0, 1);
    std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return e;
}
std::string Stem(const Path& p) { return p.stem().string(); }
std::string FileName(const Path& p) { return p.filename().string(); }
Path Join(const Path& a, const Path& b) { return a / b; }

std::string Relative(const Path& path, const Path& base) {
    std::error_code ec;
    auto r = std::filesystem::relative(path, base, ec);
    if (ec) return path.string();
    return r.generic_string();
}

std::string NormalizeSlashes(const std::string& s) {
    std::string r = s;
    std::replace(r.begin(), r.end(), '\\', '/');
    return r;
}

Path Absolute(const Path& p) {
    std::error_code ec;
    auto a = std::filesystem::absolute(p, ec);
    return ec ? p : a;
}

std::vector<DirEntry> ListDirectory(const Path& dir, bool recursive) {
    std::vector<DirEntry> out;
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) return out;
    auto add = [&](const std::filesystem::directory_entry& e) {
        DirEntry de;
        de.path = e.path();
        de.name = e.path().filename().string();
        de.isDirectory = e.is_directory(ec);
        if (!de.isDirectory) {
            de.size = e.file_size(ec);
            auto ft = e.last_write_time(ec);
            de.modified = (int64_t)std::chrono::duration_cast<std::chrono::seconds>(ft.time_since_epoch()).count();
        }
        out.push_back(de);
    };
    if (recursive) {
        for (auto it = std::filesystem::recursive_directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
            if (ec) break;
            add(*it);
        }
    } else {
        for (auto it = std::filesystem::directory_iterator(dir, ec); it != std::filesystem::directory_iterator(); it.increment(ec)) {
            if (ec) break;
            add(*it);
        }
    }
    std::sort(out.begin(), out.end(), [](const DirEntry& a, const DirEntry& b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory;
        std::string an = a.name, bn = b.name;
        std::transform(an.begin(), an.end(), an.begin(), ::tolower);
        std::transform(bn.begin(), bn.end(), bn.begin(), ::tolower);
        return an < bn;
    });
    return out;
}

int64_t LastModified(const Path& p) {
    std::error_code ec;
    auto t = std::filesystem::last_write_time(p, ec);
    if (ec) return 0;
    return (int64_t)std::chrono::duration_cast<std::chrono::seconds>(t.time_since_epoch()).count();
}

bool SetExecutable(const Path& p) {
#ifndef _WIN32
    return ::chmod(p.c_str(), 0755) == 0;
#else
    (void)p; return true;
#endif
}

Path ExecutableDirectory() {
#ifdef __EMSCRIPTEN__
    return Path("/");   // Resources/ and Templates/ are preloaded at the virtual FS root
#elif defined(_WIN32)
    char buf[MAX_PATH];
    DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    return Path(std::string(buf, n)).parent_path();
#else
    char buf[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) { buf[n] = 0; return Path(buf).parent_path(); }
    return CurrentWorkingDirectory();
#endif
}

Path UserDataDirectory(const std::string& appName) {
#ifdef __EMSCRIPTEN__
    return Path("/persist") / appName;   // IDBFS mount: stored in the browser's IndexedDB
#elif defined(_WIN32)
    char buf[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_APPDATA, nullptr, 0, buf))) return Path(buf) / appName;
    return Path(".") / appName;
#else
    const char* xdg = std::getenv("XDG_DATA_HOME");
    if (xdg && *xdg) return Path(xdg) / appName;
    const char* home = std::getenv("HOME");
    if (home && *home) return Path(home) / ".local/share" / appName;
    return Path(".") / appName;
#endif
}

Path CurrentWorkingDirectory() {
    std::error_code ec;
    auto p = std::filesystem::current_path(ec);
    return ec ? Path(".") : p;
}

std::string TimestampForFile() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y%m%d-%H%M%S", &tm);
    return buf;
}

void FileWatcher::Watch(const Path& file) {
    for (auto& i : m_items) if (i.path == file) return;
    m_items.push_back({file, LastModified(file)});
}

void FileWatcher::Unwatch(const Path& file) {
    m_items.erase(std::remove_if(m_items.begin(), m_items.end(), [&](const Item& i) { return i.path == file; }), m_items.end());
}

std::vector<Path> FileWatcher::Poll() {
    std::vector<Path> changed;
    for (auto& i : m_items) {
        int64_t t = LastModified(i.path);
        if (t != 0 && t != i.mtime) { i.mtime = t; changed.push_back(i.path); }
    }
    return changed;
}

} // namespace strata::fs
