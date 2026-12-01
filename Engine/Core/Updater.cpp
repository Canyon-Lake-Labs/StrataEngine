// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/Updater.h"
#include "Core/Json.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <array>
#include <string>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#include <winhttp.h>
#elif defined(STRATA_HAS_OPENSSL)
#include <arpa/inet.h>
#include <netdb.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#ifndef STRATA_VERSION
#define STRATA_VERSION "0.2.0"
#endif

namespace strata {
namespace {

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

#if defined(_WIN32)
std::wstring Widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), out.data(), n);
    return out;
}

std::string HttpGet(const std::string& host, const std::string& path) {
    HINTERNET session = WinHttpOpen(L"StrataEngine-Updater/0.1", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return {};
    std::wstring wHost = Widen(host), wPath = Widen(path);
    HINTERNET connection = WinHttpConnect(session, wHost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connection) { WinHttpCloseHandle(session); return {}; }
    HINTERNET request = WinHttpOpenRequest(connection, L"GET", wPath.c_str(), nullptr,
                                           WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                           WINHTTP_FLAG_SECURE);
    if (!request) { WinHttpCloseHandle(connection); WinHttpCloseHandle(session); return {}; }
    const wchar_t* headers = L"User-Agent: StrataEngine-Updater/0.1\r\nAccept: application/vnd.github+json\r\n";
    std::string body;
    if (WinHttpSendRequest(request, headers, (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(request, nullptr)) {
        DWORD status = 0, statusSize = sizeof(status);
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX);
        if (status >= 200 && status < 300) {
            DWORD available = 0;
            do {
                available = 0;
                if (!WinHttpQueryDataAvailable(request, &available) || !available) break;
                std::string chunk((size_t)available, '\0');
                DWORD read = 0;
                if (!WinHttpReadData(request, chunk.data(), available, &read) || !read) break;
                body.append(chunk.data(), read);
            } while (available > 0);
        }
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return body;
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

std::string HttpGet(const std::string& host, const std::string& path) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* addresses = nullptr;
    if (getaddrinfo(host.c_str(), "443", &hints, &addresses) != 0) return {};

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
    if (fd < 0) return {};

    SSL_CTX* ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) { close(fd); return {}; }
    SSL_CTX_set_default_verify_paths(ctx);
    SSL* ssl = SSL_new(ctx);
    if (!ssl) { SSL_CTX_free(ctx); close(fd); return {}; }
    SSL_set_tlsext_host_name(ssl, host.c_str());
    SSL_set1_host(ssl, host.c_str());
    SSL_set_fd(ssl, fd);
    std::string body;
    if (SSL_connect(ssl) == 1 && SSL_get_verify_result(ssl) == X509_V_OK) {
        std::string request = "GET " + path + " HTTP/1.1\r\nHost: " + host +
                              "\r\nUser-Agent: StrataEngine-Updater/0.1\r\n"
                              "Accept: application/vnd.github+json\r\nConnection: close\r\n\r\n";
        SSL_write(ssl, request.data(), (int)request.size());
        char buf[4096];
        int n;
        std::string raw;
        while ((n = SSL_read(ssl, buf, sizeof buf)) > 0) raw.append(buf, (size_t)n);
        size_t headerEnd = raw.find("\r\n\r\n");
        if (headerEnd != std::string::npos) {
            std::string headers = Lower(raw.substr(0, headerEnd));
            size_t statusSpace = headers.find(' ');
            int status = statusSpace == std::string::npos ? 0 : std::atoi(headers.c_str() + statusSpace + 1);
            if (status < 200 || status >= 300) {
                body.clear();
            } else {
                body = raw.substr(headerEnd + 4);
                if (headers.find("transfer-encoding: chunked") != std::string::npos)
                    body = DecodeChunked(body);
            }
        }
    }
    SSL_shutdown(ssl);
    SSL_free(ssl);
    SSL_CTX_free(ctx);
    close(fd);
    return body;
}
#else
std::string HttpGet(const std::string&, const std::string&) { return {}; }
#endif

} // namespace

std::string CurrentVersion() { return STRATA_VERSION; }

UpdateInfo CheckForUpdates() {
    UpdateInfo info;
    info.checked = true;
    info.current = CurrentVersion();
    info.url = "https://github.com/Canyon-Lake-Labs/StrataEngine/releases";

    std::string body = HttpGet("api.github.com", "/repos/Canyon-Lake-Labs/StrataEngine/releases/latest");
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
    info.ok = true;
    info.available = IsNewerVersion(info.latest, NormalizeVersion(info.current));
    return info;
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
