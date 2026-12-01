// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>

namespace strata {

struct UpdateInfo {
    bool checked = false;
    bool ok = false;
    bool available = false;
    std::string current;
    std::string latest;
    std::string url;
    std::string notes;
    std::string error;
};

// Checks the public GitHub release endpoint. Uses curl or wget on Linux and
// WinHTTP on Windows and OpenSSL sockets on Linux. Network access is optional; failure is not fatal.
UpdateInfo CheckForUpdates();
bool OpenUpdateUrl(const std::string& url);
std::string CurrentVersion();

} // namespace strata
