// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Scene/Prefab.h"
#include "Core/FileSystem.h"

namespace strata {

namespace {
void SetError(std::string* e, const std::string& m) { if (e) *e = m; }
}

std::string SanitizePrefabName(const std::string& name) {
    std::string out;
    for (char c : name) {
        bool bad = c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' ||
                   c == '<' || c == '>' || c == '|' || (unsigned char)c < 32;
        out += bad ? '_' : c;
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    return out.empty() ? "Prefab" : out;
}

Json PrefabToJson(const Scene& scene, const GameObject* root) {
    Json j;
    j["format"] = "strprefab";
    j["version"] = kPrefabVersion;
    j["name"] = root ? root->name : "";
    j["objects"] = scene.SubtreeToJson(root);
    return j;
}

bool SavePrefab(const Scene& scene, const GameObject* root, const std::string& path, std::string* error) {
    if (!root) { SetError(error, "No object to save"); return false; }
    fs::Path p(path);
    if (p.has_parent_path()) fs::CreateDirectories(p.parent_path());
    if (!fs::WriteText(p, PrefabToJson(scene, root).dump(2))) {
        SetError(error, "Cannot write " + path);
        return false;
    }
    return true;
}

GameObject* InstantiatePrefabJson(Scene& scene, const Json& prefab, GameObject* parent, std::string* error) {
    if (!prefab.is_object() || prefab.value("format", "") != "strprefab") {
        SetError(error, "Not a strprefab file");
        return nullptr;
    }
    if (prefab.value("version", 0) > kPrefabVersion) {
        SetError(error, "Prefab version is newer than this editor");
        return nullptr;
    }
    if (!prefab.contains("objects") || !prefab["objects"].is_array() || prefab["objects"].empty()) {
        SetError(error, "Prefab has no objects");
        return nullptr;
    }
    GameObject* root = scene.InstantiateObjects(prefab["objects"], parent);
    if (!root) SetError(error, "Prefab data is invalid");
    return root;
}

GameObject* InstantiatePrefabFile(Scene& scene, const std::string& path, GameObject* parent, std::string* error) {
    if (!fs::Exists(path)) { SetError(error, "Missing file " + path); return nullptr; }
    Json j = Json::parse(fs::ReadText(path), nullptr, false);
    if (j.is_discarded()) { SetError(error, "Prefab is not valid JSON"); return nullptr; }
    return InstantiatePrefabJson(scene, j, parent, error);
}

} // namespace strata
