// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>
#include <vector>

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

// Engine versions: every published release can be installed side by side under the user data
// directory and chosen per project from the Hub.
struct EngineRelease {
    std::string version;       // "0.3.1"
    std::string notes;
    std::string url;           // release page
    std::string assetName;
    std::string downloadUrl;   // empty when no package exists for this platform
};
struct InstalledEngine {
    std::string version;
    std::string editorPath;    // full path of the StrataEditor executable
    bool current = false;      // the build this program belongs to
};
// Newest first. Returns an empty list and fills `error` when the release service is unreachable.
std::vector<EngineRelease> ListEngineReleases(std::string* error);
// The running build plus everything under <user data>/engines, newest first.
std::vector<InstalledEngine> ListInstalledEngines();
// Empty when the version is not installed. The running version resolves to its own folder.
std::string EngineEditorPath(const std::string& version);
bool InstallEngine(const EngineRelease& release, std::string* error);
bool UninstallEngine(const std::string& version, std::string* error);
// True when a > b, comparing dotted numeric versions.
bool VersionNewer(const std::string& a, const std::string& b);

} // namespace strata
