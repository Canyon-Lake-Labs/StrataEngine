// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/Updater.h"
#include "Core/FileSystem.h"
#include "Core/Json.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#include <winhttp.h>
#else
#include <sys/types.h>
#include <unistd.h>
#endif

#if !defined(_WIN32) && defined(STRATA_HAS_OPENSSL)
#include <arpa/inet.h>
#include <netdb.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <sys/socket.h>
#include <sys/time.h>
#endif

#ifndef STRATA_VERSION
#define STRATA_VERSION "0.3.0"
#endif

namespace strata {
namespace {

struct HttpResponse {
    int status = 0;
    std::string location;
    std::string body;
};

std::string NormalizeVersion(std::string v) {
    while (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.erase(v.begin());
    while (!v.empty() && (v.back() == ' ' || v.back() == '\r' || v.back() == '\n')) v.pop_back();
    return v;
}

bool IsNewerVersion(const std::string& candidate, const std::string& current) {
    auto parse = [](const std::string& s) {
        int major = 0, minor = 0, patch = 0;
        char tail = 0;
        std::sscanf(s.c_str(), "%d.%d.%d%c", &major, &minor, &patch, &tail);
        return std::array<int, 3>{major, minor, patch};
    };
    auto a = parse(candidate), b = parse(current);
    for (int i = 0; i < 3; ++i) {
        if (a[i] != b[i]) return a[i] > b[i];
    }
    return false;
}

bool SplitUrl(const std::string& url, std::string& host, std::string& path) {
    const std::string prefix = "https://";
    if (url.rfind(prefix, 0) != 0) return false;
    size_t slash = url.find('/', prefix.size());
    if (slash == std::string::npos) {
        host = url.substr(prefix.size());
        path = "/";
    } else {
        host = url.substr(prefix.size(), slash - prefix.size());
        path = url.substr(slash);
    }
    return !host.empty();
}

std::string Quote(const std::string& text) {
    return "\"" + text + "\"";
}

#if defined(_WIN32)
std::wstring Widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), out.data(), n);
    return out;
}

std::string Narrow(const std::wstring& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), out.data(), n, nullptr, nullptr);
    return out;
}

HttpResponse HttpRequest(const std::string& host, const std::string& path,
                         const std::string& accept) {
    HttpResponse response;
    HINTERNET session = WinHttpOpen(L"StrataEngine-Updater/0.2", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return response;
    std::wstring wHost = Widen(host), wPath = Widen(path);
    HINTERNET connection = WinHttpConnect(session, wHost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connection) { WinHttpCloseHandle(session); return response; }
    HINTERNET request = WinHttpOpenRequest(connection, L"GET", wPath.c_str(), nullptr,
                                           WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                           WINHTTP_FLAG_SECURE);
    if (!request) { WinHttpCloseHandle(connection); WinHttpCloseHandle(session); return response; }
    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));
    std::wstring headers = L"User-Agent: StrataEngine-Updater/0.2\r\nAccept: " + Widen(accept) + L"\r\n";
    if (WinHttpSendRequest(request, headers.c_str(), (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(request, nullptr)) {
        DWORD status = 0, statusSize = sizeof(status);
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX);
        response.status = (int)status;
        wchar_t location[2048] = {};
        DWORD locationSize = sizeof(location);
        if (WinHttpQueryHeaders(request, WINHTTP_QUERY_CUSTOM, L"Location", location,
                                &locationSize, WINHTTP_NO_HEADER_INDEX))
            response.location = Narrow(location);
        if (response.status >= 200 && response.status < 300) {
            DWORD available = 0;
            do {
                available = 0;
                if (!WinHttpQueryDataAvailable(request, &available) || !available) break;
                std::string chunk((size_t)available, '\0');
                DWORD read = 0;
                if (!WinHttpReadData(request, chunk.data(), available, &read) || !read) break;
                response.body.append(chunk.data(), read);
            } while (available > 0);
        }
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return response;
}
#elif defined(STRATA_HAS_OPENSSL)
std::string Lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string DecodeChunked(const std::string& body) {
    std::string out;
    size_t pos = 0;
    while (pos < body.size()) {
        size_t lineEnd = body.find("\r\n", pos);
        if (lineEnd == std::string::npos) break;
        std::string hex = body.substr(pos, lineEnd - pos);
        size_t semi = hex.find(';');
        if (semi != std::string::npos) hex = hex.substr(0, semi);
        unsigned long size = 0;
        try { size = std::stoul(hex, nullptr, 16); } catch (...) { break; }
        pos = lineEnd + 2;
        if (size == 0) break;
        if (pos + size > body.size()) break;
        out.append(body, pos, size);
        pos += size;
        if (body.compare(pos, 2, "\r\n") == 0) pos += 2;
    }
    return out;
}

HttpResponse HttpRequest(const std::string& host, const std::string& path,
                         const std::string& accept) {
    HttpResponse response;
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* addresses = nullptr;
    if (getaddrinfo(host.c_str(), "443", &hints, &addresses) != 0) return response;

    int fd = -1;
    for (addrinfo* a = addresses; a; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0) continue;
        timeval tv{12, 0};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
        if (connect(fd, a->ai_addr, (socklen_t)a->ai_addrlen) == 0) break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(addresses);
    if (fd < 0) return response;

    SSL_CTX* ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) { close(fd); return response; }
    SSL_CTX_set_default_verify_paths(ctx);
    SSL* ssl = SSL_new(ctx);
    if (!ssl) { SSL_CTX_free(ctx); close(fd); return response; }
    SSL_set_tlsext_host_name(ssl, host.c_str());
    SSL_set1_host(ssl, host.c_str());
    SSL_set_fd(ssl, fd);
    if (SSL_connect(ssl) == 1 && SSL_get_verify_result(ssl) == X509_V_OK) {
        std::string request = "GET " + path + " HTTP/1.1\r\nHost: " + host +
                              "\r\nUser-Agent: StrataEngine-Updater/0.2\r\nAccept: " + accept +
                              "\r\nConnection: close\r\n\r\n";
        SSL_write(ssl, request.data(), (int)request.size());
        char buf[4096];
        int n;
        std::string raw;
        while ((n = SSL_read(ssl, buf, sizeof buf)) > 0) raw.append(buf, (size_t)n);
        size_t headerEnd = raw.find("\r\n\r\n");
        if (headerEnd != std::string::npos) {
            std::string rawHeaders = raw.substr(0, headerEnd);
            std::string headers = Lower(rawHeaders);
            size_t statusSpace = headers.find(' ');
            response.status = statusSpace == std::string::npos
                                  ? 0 : std::atoi(headers.c_str() + statusSpace + 1);
            size_t location = headers.find("\r\nlocation:");
            if (location != std::string::npos) {
                size_t start = location + 11;
                while (start < rawHeaders.size() && (rawHeaders[start] == ' ' || rawHeaders[start] == '\t')) ++start;
                size_t end = rawHeaders.find("\r\n", start);
                response.location = rawHeaders.substr(start, end == std::string::npos ? std::string::npos : end - start);
            }
            if (response.status >= 200 && response.status < 300) {
                response.body = raw.substr(headerEnd + 4);
                if (headers.find("transfer-encoding: chunked") != std::string::npos)
                    response.body = DecodeChunked(response.body);
            }
        }
    }
    SSL_shutdown(ssl);
    SSL_free(ssl);
    SSL_CTX_free(ctx);
    close(fd);
    return response;
}
#else
HttpResponse HttpRequest(const std::string&, const std::string&, const std::string&) { return {}; }
#endif

std::string HttpGetUrl(const std::string& initial, const std::string& accept) {
    std::string url = initial;
    for (int redirect = 0; redirect < 6 && !url.empty(); ++redirect) {
        std::string host, path;
        if (!SplitUrl(url, host, path)) return {};
        HttpResponse response = HttpRequest(host, path, accept);
        if (response.status >= 200 && response.status < 300) return response.body;
        if (response.status >= 300 && response.status < 400 && !response.location.empty()) {
            if (response.location.rfind("https://", 0) == 0) {
                url = response.location;
            } else if (response.location[0] == '/') {
                url = "https://" + host + response.location;
            } else {
                return {};
            }
            continue;
        }
        return {};
    }
    return {};
}

bool EndsWith(const std::string& value, const std::string& suffix) {
    return value.size() >= suffix.size() &&
           value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

} // namespace

std::string CurrentVersion() { return STRATA_VERSION; }

UpdateInfo CheckForUpdates() {
    UpdateInfo info;
    info.checked = true;
    info.current = CurrentVersion();
    info.url = "https://github.com/Canyon-Lake-Labs/StrataEngine/releases";

    std::string body = HttpGetUrl(
        "https://api.github.com/repos/Canyon-Lake-Labs/StrataEngine/releases/latest",
        "application/vnd.github+json");
    if (body.empty()) {
        info.error = "Could not reach the release service. Check your network or open the releases page.";
        return info;
    }
    Json j = Json::parse(body, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        info.error = "The release service returned an unreadable response.";
        return info;
    }
    info.latest = NormalizeVersion(GetOr<std::string>(j, "tag_name", ""));
    info.url = GetOr<std::string>(j, "html_url", info.url);
    info.notes = GetOr<std::string>(j, "body", "");
    if (info.latest.empty()) {
        info.error = "No published release was found.";
        return info;
    }

    std::string selectedName, selectedUrl;
    if (j.contains("assets") && j["assets"].is_array()) {
        for (const auto& asset : j["assets"]) {
            std::string name = GetOr<std::string>(asset, "name", "");
            std::string url = GetOr<std::string>(asset, "browser_download_url", "");
            if (name.empty() || url.empty()) continue;
#if defined(_WIN32)
            bool platformMatch = name.find("win") != std::string::npos && EndsWith(name, ".zip");
#else
            bool platformMatch = name.find("linux") != std::string::npos &&
                                 (EndsWith(name, ".tar.gz") || EndsWith(name, ".tgz"));
#endif
            if (platformMatch) { selectedName = name; selectedUrl = url; break; }
        }
    }
    info.assetName = selectedName;
    info.downloadUrl = selectedUrl;
    info.ok = true;
    info.available = IsNewerVersion(info.latest, NormalizeVersion(info.current));
    return info;
}

bool DownloadUpdate(const UpdateInfo& info, std::string* savedPath, std::string* error) {
    if (info.downloadUrl.empty()) {
        if (error) *error = "No update package is attached for this platform.";
        return false;
    }
    std::string data = HttpGetUrl(info.downloadUrl, "application/octet-stream");
    if (data.empty()) {
        if (error) *error = "The update package could not be downloaded.";
        return false;
    }
    std::string name = info.assetName.empty() ? "StrataEngine-update" : info.assetName;
    name = fs::FileName(fs::Path(name));
    if (name.empty()) name = "StrataEngine-update";
    fs::Path dir = fs::UserDataDirectory() / "updates";
    if (!fs::CreateDirectories(dir)) {
        if (error) *error = "Could not create the update directory.";
        return false;
    }
    fs::Path path = dir / name;
    if (!fs::WriteBinary(path, data.data(), data.size())) {
        if (error) *error = "Could not save the update package.";
        return false;
    }
    if (savedPath) *savedPath = path.string();
    return true;
}

bool InstallUpdate(const std::string& archivePath, const std::string& appName, std::string* error) {
    fs::Path updates = fs::UserDataDirectory() / "updates";
    fs::Path staging = updates / "staging";
    fs::RemoveRecursive(staging);
    if (!fs::CreateDirectories(staging)) {
        if (error) *error = "Could not create the update staging directory.";
        return false;
    }
    fs::Path archive(archivePath);
    std::string extension = fs::Extension(archive);
    std::string extract = "tar -x" + std::string(extension == "gz" || extension == "tgz" ? "zf" : "f") +
                          " " + Quote(archive.string()) + " -C " + Quote(staging.string());
    if (std::system(extract.c_str()) != 0) {
        if (error) *error = "Could not extract the update package. tar is required.";
        return false;
    }

    fs::Path packageRoot = staging;
    auto entries = fs::ListDirectory(staging);
    if (entries.size() == 1 && entries[0].isDirectory) packageRoot = entries[0].path;
    if (fs::ListDirectory(packageRoot).empty()) {
        if (error) *error = "The update package was empty.";
        return false;
    }

    fs::Path installDir = fs::ExecutableDirectory();
    std::string executable = appName;
#if defined(_WIN32)
    if (!EndsWith(executable, ".exe")) executable += ".exe";
#endif
    fs::Path targetExe = installDir / executable;
    if (!fs::IsFile(targetExe)) {
        if (error) *error = "The installed application was not found next to the updater.";
        return false;
    }

#if defined(_WIN32)
    fs::Path script = updates / "apply-update.bat";
    std::string text = "@echo off\r\nsetlocal\r\n"
                       "set \"NEW=" + packageRoot.string() + "\"\r\n"
                       "set \"INSTALL=" + installDir.string() + "\"\r\n"
                       ":wait\r\n"
                       "tasklist /FI \"IMAGENAME eq " + executable + "\" 2>nul | find /I \"" + executable + "\" >nul\r\n"
                       "if not errorlevel 1 (\r\n"
                       "  timeout /t 1 /nobreak >nul\r\n"
                       "  goto wait\r\n"
                       ")\r\n"
                       "xcopy \"%NEW%\\*\" \"%INSTALL%\\\" /E /I /Y >nul\r\n"
                       "start \"\" \"%INSTALL%\\" + executable + "\"\r\n";
    if (!fs::WriteText(script, text)) {
        if (error) *error = "Could not write the update installer.";
        return false;
    }
    std::wstring wscript = Widen(script.string());
    // SW_HIDE keeps the updater batch helper from flashing a console window.
    if ((INT_PTR)ShellExecuteW(nullptr, L"open", wscript.c_str(), nullptr, nullptr, SW_HIDE) <= 32) {
        if (error) *error = "Could not launch the update installer.";
        return false;
    }
#else
    fs::Path script = updates / "apply-update.sh";
    std::string text = "#!/bin/sh\n"
                       "while pgrep -x " + Quote(appName) + " >/dev/null 2>&1; do sleep 1; done\n"
                       "cp -a " + Quote(packageRoot.string() + "/.") + " " + Quote(installDir.string() + "/") + "\n"
                       "exec " + Quote((installDir / appName).string()) + "\n";
    if (!fs::WriteText(script, text)) {
        if (error) *error = "Could not write the update installer.";
        return false;
    }
    fs::SetExecutable(script);
    pid_t pid = fork();
    if (pid == 0) {
        execl("/bin/sh", "sh", script.c_str(), (char*)nullptr);
        _exit(127);
    }
    if (pid < 0) {
        if (error) *error = "Could not launch the update installer.";
        return false;
    }
#endif
    return true;
}

namespace {
// Picks this platform's package out of a release's asset list.
void PickAsset(const Json& release, std::string& name, std::string& url) {
    if (!release.contains("assets") || !release["assets"].is_array()) return;
    for (const auto& asset : release["assets"]) {
        std::string n = GetOr<std::string>(asset, "name", "");
        std::string u = GetOr<std::string>(asset, "browser_download_url", "");
        if (n.empty() || u.empty()) continue;
#if defined(_WIN32)
        bool match = n.find("win") != std::string::npos && EndsWith(n, ".zip");
#else
        bool match = n.find("linux") != std::string::npos && (EndsWith(n, ".tar.gz") || EndsWith(n, ".tgz"));
#endif
        if (match) { name = n; url = u; return; }
    }
}

fs::Path EnginesDir() { return fs::UserDataDirectory() / "engines"; }

const char* EditorFile() {
#if defined(_WIN32)
    return "StrataEditor.exe";
#else
    return "StrataEditor";
#endif
}

bool SafeVersion(const std::string& v) {
    if (v.empty() || v.size() > 32) return false;
    for (char c : v) if (!std::isalnum((unsigned char)c) && c != '.' && c != '-' && c != '_') return false;
    return v.find("..") == std::string::npos;
}
} // namespace

bool VersionNewer(const std::string& a, const std::string& b) {
    return IsNewerVersion(NormalizeVersion(a), NormalizeVersion(b));
}

std::vector<EngineRelease> ListEngineReleases(std::string* error) {
    std::vector<EngineRelease> out;
    std::string body = HttpGetUrl(
        "https://api.github.com/repos/Canyon-Lake-Labs/StrataEngine/releases?per_page=50",
        "application/vnd.github+json");
    if (body.empty()) {
        if (error) *error = "Could not reach the release service. Check your network.";
        return out;
    }
    Json j = Json::parse(body, nullptr, false);
    if (j.is_discarded() || !j.is_array()) {
        if (error) *error = "The release service returned an unreadable response.";
        return out;
    }
    for (const auto& r : j) {
        if (GetOr<bool>(r, "draft", false)) continue;
        EngineRelease e;
        e.version = NormalizeVersion(GetOr<std::string>(r, "tag_name", ""));
        if (!SafeVersion(e.version)) continue;
        e.url = GetOr<std::string>(r, "html_url", "");
        e.notes = GetOr<std::string>(r, "body", "");
        PickAsset(r, e.assetName, e.downloadUrl);
        out.push_back(std::move(e));
    }
    std::stable_sort(out.begin(), out.end(), [](const EngineRelease& a, const EngineRelease& b) {
        return IsNewerVersion(a.version, b.version);
    });
    return out;
}

std::vector<InstalledEngine> ListInstalledEngines() {
    std::vector<InstalledEngine> out;
    InstalledEngine cur;
    cur.version = CurrentVersion();
    cur.editorPath = (fs::ExecutableDirectory() / EditorFile()).string();
    cur.current = true;
    out.push_back(cur);
    for (const auto& e : fs::ListDirectory(EnginesDir())) {
        if (!e.isDirectory) continue;
        std::string v = fs::FileName(e.path);
        if (v == cur.version || !SafeVersion(v)) continue;
        fs::Path exe = e.path / EditorFile();
        if (!fs::IsFile(exe)) continue;
        InstalledEngine ie;
        ie.version = v;
        ie.editorPath = exe.string();
        out.push_back(ie);
    }
    std::stable_sort(out.begin(), out.end(), [](const InstalledEngine& a, const InstalledEngine& b) {
        return IsNewerVersion(a.version, b.version);
    });
    return out;
}

std::string EngineEditorPath(const std::string& version) {
    std::string v = NormalizeVersion(version);
    for (const auto& e : ListInstalledEngines()) if (e.version == v) return e.editorPath;
    return {};
}

bool InstallEngine(const EngineRelease& release, std::string* error) {
    if (!SafeVersion(release.version)) { if (error) *error = "Invalid version."; return false; }
    if (!EngineEditorPath(release.version).empty()) return true;
    UpdateInfo info;
    info.assetName = release.assetName;
    info.downloadUrl = release.downloadUrl;
    std::string archive;
    if (!DownloadUpdate(info, &archive, error)) return false;

    fs::Path staging = fs::UserDataDirectory() / "updates" / ("engine-" + release.version);
    fs::RemoveRecursive(staging);
    if (!fs::CreateDirectories(staging)) { if (error) *error = "Could not create a staging folder."; return false; }
    std::string ext = fs::Extension(fs::Path(archive));
    std::string cmd = "tar -x" + std::string(ext == "gz" || ext == "tgz" ? "zf " : "f ") +
                      Quote(archive) + " -C " + Quote(staging.string());
    if (std::system(cmd.c_str()) != 0) {
        fs::RemoveRecursive(staging);
        if (error) *error = "Could not extract the package. tar is required.";
        return false;
    }
    fs::Path root = staging;
    auto entries = fs::ListDirectory(staging);
    if (entries.size() == 1 && entries[0].isDirectory) root = entries[0].path;
    if (!fs::IsFile(root / EditorFile())) {
        fs::RemoveRecursive(staging);
        if (error) *error = "The package does not contain a Strata editor.";
        return false;
    }
    fs::Path dest = EnginesDir() / release.version;
    fs::RemoveRecursive(dest);
    if (!fs::CreateDirectories(EnginesDir()) || !fs::Move(root, dest)) {
        fs::RemoveRecursive(staging);
        if (error) *error = "Could not move the engine into place.";
        return false;
    }
    fs::RemoveRecursive(staging);
    fs::Remove(fs::Path(archive));
#if !defined(_WIN32)
    for (const char* n : {"StrataEditor", "StrataHub", "StrataPlayer", "StrataLauncher"}) fs::SetExecutable(dest / n);
#endif
    return true;
}

bool UninstallEngine(const std::string& version, std::string* error) {
    std::string v = NormalizeVersion(version);
    if (!SafeVersion(v)) { if (error) *error = "Invalid version."; return false; }
    if (v == CurrentVersion()) { if (error) *error = "The running engine cannot be removed."; return false; }
    fs::Path dir = EnginesDir() / v;
    if (!fs::IsDirectory(dir)) { if (error) *error = "That version is not installed."; return false; }
    if (!fs::RemoveRecursive(dir)) { if (error) *error = "Could not delete the engine folder."; return false; }
    return true;
}

bool OpenUpdateUrl(const std::string& url) {
    if (url.rfind("https://", 0) != 0 && url.rfind("http://", 0) != 0) return false;
#if defined(_WIN32)
    std::wstring w = Widen(url);
    return (INT_PTR)ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32;
#elif defined(__APPLE__)
    return std::system(("open \"" + url + "\"").c_str()) == 0;
#else
    return std::system(("xdg-open \"" + url + "\" >/dev/null 2>&1 &").c_str()) == 0;
#endif
}

} // namespace strata
