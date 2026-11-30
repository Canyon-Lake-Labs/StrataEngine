// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Assets/Project.h"
#include <string>

namespace strata {

struct BuildResult {
    bool ok = false;
    std::string error;          // set when !ok
    fs::Path playerPath;        // exported player executable
    fs::Path launcherUnix;      // run.sh
    fs::Path launcherWindows;   // run.bat
};

// Exports a standalone, editor-free build: <dest>/<name>.strataproj, <dest>/Assets/,
// the player executable, and run.sh / run.bat launchers. Project-relative paths are preserved.
// Rejects an empty/invalid destination, a destination inside the project, and a missing player.
BuildResult ExportStandalone(const Project& project, const fs::Path& destDir, const fs::Path& playerExe);

// Default player location: StrataPlayer(.exe) next to the running executable. Empty when absent.
fs::Path FindPlayerExecutable();

// Default export folder: <project.root>/Build/<project.name>.
fs::Path DefaultExportDir(const Project& project);

} // namespace strata
