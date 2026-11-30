// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/Updater.h"
#include "Core/Json.h"
#include <cstdio>
#include <cstdlib>
#include <sstream>

#ifndef STRATA_VERSION
#define STRATA_VERSION "0.1.0"
#endif

namespace strata {
namespace {

std::string RunCapture(const std::string& cmd) {
    std::string out;
#if defined(_WIN32)
    FILE* p = _popen(cmd.c_str(), "r");
#else
    FILE* p = popen(cmd.c_str(), "r");
#endif
    if (!p) return out;
    char buf[2048];
    while (fgets(buf, sizeof buf, p)) out += buf;
#if defined(_WIN32)
    _pclose(p);
#else
    pclose(p);
#endif
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return out;
}

std::string NormalizeVersion(std::string v) {
    while (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.erase(v.begin());
    while (!v.empty() && v.back() == ' ') v.pop_back();
    return v;
}

} // namespace

std::string CurrentVersion() { return STRATA_VERSION; }

UpdateInfo CheckForUpdates() {
    UpdateInfo info;
    info.checked = true;
    info.current = CurrentVersion();
    info.url = "https://github.com/Canyon-Lake-Labs/StrataEngine/releases";

    const char* api = "https://api.github.com/repos/Canyon-Lake-Labs/StrataEngine/releases/latest";
#if defined(_WIN32)
    std::string cmd = "powershell -NoProfile -Command \"(Invoke-WebRequest -UseBasicParsing '" +
                      std::string(api) + "').Content\" 2>NUL";
#else
    std::string cmd = "curl -fsSL --max-time 12 " + std::string(api) +
                      " 2>/dev/null || wget -qO- --timeout=12 " + std::string(api) + " 2>/dev/null";
#endif
    std::string body = RunCapture(cmd);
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
    info.available = info.latest != NormalizeVersion(info.current);
    return info;
}

bool OpenUpdateUrl(const std::string& url) {
    if (url.rfind("https://", 0) != 0 && url.rfind("http://", 0) != 0) return false;
#if defined(_WIN32)
    return std::system(("start \"\" \"" + url + "\"").c_str()) == 0;
#elif defined(__APPLE__)
    return std::system(("open \"" + url + "\"").c_str()) == 0;
#else
    return std::system(("xdg-open \"" + url + "\" >/dev/null 2>&1 &").c_str()) == 0;
#endif
}

} // namespace strata
