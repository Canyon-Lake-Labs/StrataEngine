// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/FileSystem.h"
#include "Core/Json.h"
#include <cstdint>
#include <string>
#include <vector>

namespace strata {

class Scene;

// A .strsave file is JSON: the full scene document at save time plus the
// player/camera transforms. It restores everything the .strscene format
// serializes (objects, transforms, component fields). It does NOT capture Lua
// script variables, in-flight physics contacts, audio playback position or
// pending entity I/O delays - those restart when a save is loaded.
struct SaveData {
    std::string name;            // display name
    int64_t timestamp = 0;       // unix seconds
    std::string projectName;
    std::string engineVersion;
    std::string scenePath;       // project-relative path the scene was loaded from
    std::string sceneName;
    Json scene;                  // Scene::ToJson()
    Json vars = Json::object();  // Lua Save.set/get variables
    bool hasPlayer = false;
    Vec3 playerPosition;
    Vec3 playerEuler;
    bool hasCamera = false;      // primary camera world pose
    Vec3 cameraPosition;
    Vec3 cameraEuler;
};

struct SaveInfo {
    fs::Path path;
    std::string stem;            // file name without extension
    std::string name;
    int64_t timestamp = 0;
    std::string sceneName;
    bool valid = false;
    std::string error;           // set when !valid
};

fs::Path SavesDirectory(const fs::Path& projectRoot);          // <root>/Saves
std::string SanitizeSaveName(const std::string& name);         // filesystem-safe stem, never empty
fs::Path SavePathFor(const fs::Path& dir, const std::string& stem);
std::string UniqueSaveStem(const fs::Path& dir, const std::string& base);

Json SaveToJson(const SaveData& s);
bool SaveFromJson(const Json& j, SaveData& out, std::string* error = nullptr);
bool WriteSave(const fs::Path& file, const SaveData& s, std::string* error = nullptr);   // temp file + rename
bool ReadSave(const fs::Path& file, SaveData& out, std::string* error = nullptr);

// Lists *.strsave, newest first. Unreadable files are returned with valid=false.
std::vector<SaveInfo> ListSaves(const fs::Path& dir);
const SaveInfo* NewestValidSave(const std::vector<SaveInfo>& saves);
bool DeleteSave(const fs::Path& file, std::string* error = nullptr);

SaveData CaptureSave(const Scene& scene, const std::string& displayName, const std::string& projectName,
                     const std::string& scenePathRelative);
// Replaces the scene contents and re-applies the saved player transform.
bool ApplySave(Scene& scene, const SaveData& s, std::string* error = nullptr);
// Re-applies only the player/camera pose (call again after Runtime::Start, which repositions Player).
void ApplySavedPlayerPose(Scene& scene, const SaveData& s);

std::string FormatSaveTimestamp(int64_t unixSeconds);          // "YYYY-MM-DD HH:MM"

} // namespace strata
