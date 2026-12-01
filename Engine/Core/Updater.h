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
    std::string assetName;
    std::string downloadUrl;
};

// Checks the public GitHub release endpoint using WinHTTP on Windows and
// OpenSSL sockets on Linux. Network access is optional; failure is not fatal.
UpdateInfo CheckForUpdates();
bool DownloadUpdate(const UpdateInfo& info, std::string* savedPath, std::string* error);
bool InstallUpdate(const std::string& archivePath, const std::string& appName, std::string* error);
bool OpenUpdateUrl(const std::string& url);
std::string CurrentVersion();

} // namespace strata
