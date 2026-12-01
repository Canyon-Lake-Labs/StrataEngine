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

// Files "Compile Game" packages. `player` is the game runtime exe; `gameLib` and `launcher`
// are only needed for BuildSettings::Output::Library.
struct CompileInputs {
    fs::Path player;
    fs::Path gameLib;    // StrataGame.dll / libStrataGame.so
    fs::Path launcher;   // StrataLauncher(.exe)
};

struct CompileResult : BuildResult {
    fs::Path pakPath;
    fs::Path libraryPath;     // Library output only
    int filesPacked = 0;
    int scriptsCompiled = 0;
};

// Compiles the project into a distributable game folder (Windows / Linux):
//   Executable: <name>(.exe) + <name>.pak
//   Library:    <name>(.exe) launcher + game.dll|game.so + <name>.pak
// All Assets/ files, plus the .strataproj, go into the .pak; in Compiled mode scripts are
// stored as stripped Lua bytecode, so no script source and no engine source ships.
CompileResult CompileGame(const Project& project, const fs::Path& destDir, const CompileInputs& in);

// Locates the library/launcher artifacts next to the running editor. Empty when absent.
fs::Path FindGameLibrary();
fs::Path FindLauncherExecutable();

// Default player location: StrataPlayer(.exe) next to the running executable. Empty when absent.
fs::Path FindPlayerExecutable();

// Default export folder: <project.root>/Build/<project.name>.
fs::Path DefaultExportDir(const Project& project);

} // namespace strata
