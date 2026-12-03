// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Assets/Project.h"
#include <algorithm>

namespace strata {

Json BuildSettings::ToJson() const {
    Json j;
    j["backend"] = backend == Backend::Compiled ? "compiled" : "interpreted";
    j["output"] = output == Output::Library ? "library" : "executable";
    j["executableName"] = executableName;
    j["outputFolder"] = outputFolder;
    return j;
}

BuildSettings BuildSettings::FromJson(const Json& j) {
    BuildSettings b;
    if (!j.is_object()) return b;
    b.backend = GetOr<std::string>(j, "backend", "compiled") == "interpreted" ? Backend::Interpreted : Backend::Compiled;
    b.output = GetOr<std::string>(j, "output", "executable") == "library" ? Output::Library : Output::Executable;
    b.executableName = GetOr<std::string>(j, "executableName", "");
    b.outputFolder = GetOr<std::string>(j, "outputFolder", "");
    return b;
}

Json Project::ToJson() const {
    Json j;
    j["format"] = "strataproj";
    j["version"] = 1;
    j["name"] = name;
    j["startScene"] = startScene;
    j["engineVersion"] = STRATA_VERSION;
    j["presentation"] = presentation.ToJson();
    j["build"] = build.ToJson();
    j["weaponsEnabled"] = weaponsEnabled;
    return j;
}

bool Project::Save(std::string* error) const {
    if (!fs::WriteText(file, ToJson().dump(2))) {
        if (error) *error = "cannot write " + file.string();
        return false;
    }
    return true;
}

bool Project::Load(const fs::Path& projFile, Project& out, std::string* error) {
    if (!fs::Exists(projFile)) { if (error) *error = "not found: " + projFile.string(); return false; }
    Json j = Json::parse(fs::ReadText(projFile), nullptr, false);
    if (j.is_discarded() || GetOr<std::string>(j, "format", "") != "strataproj") {
        if (error) *error = "not a valid .strataproj: " + projFile.string();
        return false;
    }
    out = Project();
    out.name = GetOr<std::string>(j, "name", "Untitled");
    out.startScene = GetOr<std::string>(j, "startScene", "");
    out.engineVersion = GetOr<std::string>(j, "engineVersion", "");
    if (j.contains("presentation")) out.presentation = PresentationConfig::FromJson(j["presentation"]);
    if (j.contains("build")) out.build = BuildSettings::FromJson(j["build"]);
    out.weaponsEnabled = j.value("weaponsEnabled", true);
    out.file = fs::Absolute(projFile);
    out.root = out.file.parent_path();
    return true;
}

bool Project::Create(const fs::Path& parentDir, const std::string& name, Project& out, std::string* error) {
    fs::Path root = parentDir / name;
    fs::Path file = root / (name + ".strataproj");
    if (fs::Exists(file)) { if (error) *error = "a project already exists at " + root.string(); return false; }
    if (!fs::CreateDirectories(root / "Assets" / "Scenes") || !fs::CreateDirectories(root / "Assets" / "Scripts") ||
        !fs::CreateDirectories(root / "Assets" / "Models") || !fs::CreateDirectories(root / "Assets" / "Textures") ||
        !fs::CreateDirectories(root / "Assets" / "Audio")) {
        if (error) *error = "cannot create folders under " + root.string();
        return false;
    }
    out = Project();
    out.name = name;
    out.root = fs::Absolute(root);
    out.file = out.root / (name + ".strataproj");
    out.startScene = "Assets/Scenes/Main.strscene";
    return out.Save(error);
}

AssetKind ClassifyAsset(const fs::Path& p) {
    if (fs::IsDirectory(p)) return AssetKind::Folder;
    std::string e = fs::Extension(p);
    if (e == "strscene") return AssetKind::Scene;
    if (e == "strprefab") return AssetKind::Prefab;
    if (e == "strweapon") return AssetKind::Weapon;
    if (e == "obj" || e == "gltf" || e == "glb") return AssetKind::Mesh;
    if (e == "png" || e == "jpg" || e == "jpeg" || e == "tga" || e == "bmp") return AssetKind::Texture;
    if (e == "wav" || e == "mp3" || e == "ogg") return AssetKind::Audio;
    if (e == "lua" || e == "gd" || e == "gds") return AssetKind::Script;
    return AssetKind::Unknown;
}

const char* AssetKindName(AssetKind k) {
    switch (k) {
    case AssetKind::Scene: return "Scene";
    case AssetKind::Mesh: return "Mesh";
    case AssetKind::Texture: return "Texture";
    case AssetKind::Audio: return "Audio";
    case AssetKind::Script: return "Script";
    case AssetKind::Prefab: return "Prefab";
    case AssetKind::Weapon: return "Weapon";
    case AssetKind::Folder: return "Folder";
    default: return "File";
    }
}

static fs::Path RecentFile() { return fs::UserDataDirectory() / "recent_projects.json"; }

std::vector<std::string> LoadRecentProjects() {
    std::vector<std::string> out;
    Json j = Json::parse(fs::ReadText(RecentFile()), nullptr, false);
    if (j.is_array())
        for (auto& e : j)
            if (e.is_string() && fs::Exists(e.get<std::string>())) out.push_back(e.get<std::string>());
    return out;
}

void AddRecentProject(const std::string& projFile) {
    auto list = LoadRecentProjects();
    list.erase(std::remove(list.begin(), list.end(), projFile), list.end());
    list.insert(list.begin(), projFile);
    if (list.size() > 10) list.resize(10);
    fs::CreateDirectories(fs::UserDataDirectory());
    fs::WriteText(RecentFile(), Json(list).dump(2));
}

} // namespace strata
