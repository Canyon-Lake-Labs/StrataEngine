// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/FileSystem.h"
#include "Core/Json.h"
#include "Runtime/PresentationConfig.h"
#include <string>
#include <vector>

namespace strata {

// How "Compile Game" packages the project (Windows / Linux only).
//   Interpreted: scripts ship as source text.  Compiled: scripts are precompiled to Lua
//   bytecode, so the build holds no script source (the "IL2CPP-style" option).
//   Executable: one game exe + .pak.  Library: game.dll / game.so + a small launcher exe.
struct BuildSettings {
    enum class Backend { Interpreted, Compiled };
    enum class Output { Executable, Library };
    Backend backend = Backend::Compiled;
    Output output = Output::Executable;
    std::string executableName;      // empty = project name
    std::string outputFolder;        // empty = <project>/Build/<name>

    Json ToJson() const;
    static BuildSettings FromJson(const Json& j);
};

// A project is a folder containing <name>.strataproj and an Assets/ directory.
struct Project {
    std::string name = "Untitled";
    std::string startScene;          // project-relative path of the scene to open / play
    std::string engineVersion;
    fs::Path root;                   // folder containing the .strataproj
    fs::Path file;                   // full path of the .strataproj
    PresentationConfig presentation; // standalone player splash/menu (editor ignores it)
    BuildSettings build;
    bool weaponsEnabled = true;      // false: weapons, view model and crosshair are off in play and in the game

    fs::Path AssetsDir() const { return root / "Assets"; }
    fs::Path SavesDir() const { return root / "Saves"; }
    bool Valid() const { return !root.empty(); }

    Json ToJson() const;
    bool Save(std::string* error = nullptr) const;
    static bool Load(const fs::Path& projFile, Project& out, std::string* error = nullptr);
    // Creates folders + .strataproj. Returns false when the folder already holds a project.
    static bool Create(const fs::Path& parentDir, const std::string& name, Project& out,
                       std::string* error = nullptr);
};

// Asset kinds the browser/importer understand, derived from the extension.
enum class AssetKind { Unknown, Scene, Mesh, Texture, Audio, Script, Prefab, Weapon, Folder };
AssetKind ClassifyAsset(const fs::Path& p);
const char* AssetKindName(AssetKind k);

// Recently used projects, stored in the user data directory.
std::vector<std::string> LoadRecentProjects();
void AddRecentProject(const std::string& projFile);

} // namespace strata
