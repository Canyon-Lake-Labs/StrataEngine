// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Runtime/SaveGame.h"
#include "Scene/Scene.h"
#include <algorithm>
#include <cctype>
#include <ctime>

namespace strata {

namespace {
constexpr const char* kExt = ".strsave";
}

fs::Path SavesDirectory(const fs::Path& projectRoot) { return projectRoot / "Saves"; }

std::string SanitizeSaveName(const std::string& name) {
    std::string out;
    for (unsigned char c : name) {
        if (std::isalnum(c) || c == '-' || c == '_') out += (char)c;
        else if (c == ' ' || c == '.') out += '_';
        if (out.size() >= 48) break;
    }
    while (!out.empty() && out.front() == '_') out.erase(out.begin());
    return out.empty() ? "save" : out;
}

fs::Path SavePathFor(const fs::Path& dir, const std::string& stem) { return dir / (SanitizeSaveName(stem) + kExt); }

std::string UniqueSaveStem(const fs::Path& dir, const std::string& base) {
    std::string stem = SanitizeSaveName(base);
    if (!fs::Exists(SavePathFor(dir, stem))) return stem;
    for (int i = 2; i < 10000; ++i) {
        std::string cand = stem + "_" + std::to_string(i);
        if (!fs::Exists(SavePathFor(dir, cand))) return cand;
    }
    return stem + "_" + std::to_string((long long)std::time(nullptr));
}

Json SaveToJson(const SaveData& s) {
    Json j;
    j["format"] = "strsave";
    j["version"] = 1;
    j["name"] = s.name;
    j["timestamp"] = s.timestamp;
    j["project"] = s.projectName;
    j["engineVersion"] = s.engineVersion;
    j["scenePath"] = s.scenePath;
    j["sceneName"] = s.sceneName;
    if (s.hasPlayer) j["player"] = Json{{"position", ToJson(s.playerPosition)}, {"euler", ToJson(s.playerEuler)}};
    if (s.hasCamera) j["camera"] = Json{{"position", ToJson(s.cameraPosition)}, {"euler", ToJson(s.cameraEuler)}};
    j["scene"] = s.scene;
    if (s.vars.is_object() && !s.vars.empty()) j["vars"] = s.vars;
    return j;
}

bool SaveFromJson(const Json& j, SaveData& out, std::string* error) {
    auto fail = [&](const char* m) { if (error) *error = m; return false; };
    if (!j.is_object() || GetOr<std::string>(j, "format", "") != "strsave") return fail("not a .strsave document");
    if (GetOr(j, "version", 0) > 1) return fail("save was made by a newer engine version");
    if (!j.contains("scene") || !j["scene"].is_object()) return fail("save has no scene data");
    SaveData s;
    s.name = GetOr<std::string>(j, "name", "Save");
    s.timestamp = GetOr<int64_t>(j, "timestamp", 0);
    s.projectName = GetOr<std::string>(j, "project", "");
    s.engineVersion = GetOr<std::string>(j, "engineVersion", "");
    s.scenePath = GetOr<std::string>(j, "scenePath", "");
    s.sceneName = GetOr<std::string>(j, "sceneName", "");
    s.scene = j["scene"];
    if (j.contains("vars") && j["vars"].is_object()) s.vars = j["vars"];
    if (j.contains("player") && j["player"].is_object()) {
        s.hasPlayer = true;
        s.playerPosition = GetVec3(j["player"], "position");
        s.playerEuler = GetVec3(j["player"], "euler");
    }
    if (j.contains("camera") && j["camera"].is_object()) {
        s.hasCamera = true;
        s.cameraPosition = GetVec3(j["camera"], "position");
        s.cameraEuler = GetVec3(j["camera"], "euler");
    }
    out = std::move(s);
    return true;
}

bool WriteSave(const fs::Path& file, const SaveData& s, std::string* error) {
    if (!fs::CreateDirectories(file.parent_path())) {
        if (error) *error = "cannot create save folder " + file.parent_path().string();
        return false;
    }
    fs::Path tmp = file;
    tmp += ".tmp";
    if (!fs::WriteText(tmp, SaveToJson(s).dump(1))) {
        if (error) *error = "cannot write " + tmp.string() + " (disk full or read-only?)";
        return false;
    }
    if (!fs::Move(tmp, file)) {
        fs::Remove(tmp);
        if (error) *error = "cannot finalize " + file.string();
        return false;
    }
    return true;
}

bool ReadSave(const fs::Path& file, SaveData& out, std::string* error) {
    if (!fs::Exists(file)) { if (error) *error = "save not found: " + file.string(); return false; }
    Json j = Json::parse(fs::ReadText(file), nullptr, false);
    if (j.is_discarded()) { if (error) *error = "corrupt save (invalid JSON)"; return false; }
    return SaveFromJson(j, out, error);
}

std::vector<SaveInfo> ListSaves(const fs::Path& dir) {
    std::vector<SaveInfo> out;
    if (!fs::IsDirectory(dir)) return out;
    for (const auto& e : fs::ListDirectory(dir)) {
        if (e.isDirectory || fs::Extension(e.path) != "strsave") continue;
        SaveInfo info;
        info.path = e.path;
        info.stem = fs::Stem(e.path);
        info.name = info.stem;
        info.timestamp = e.modified;
        SaveData data;
        if (ReadSave(e.path, data, &info.error)) {
            info.valid = true;
            info.name = data.name.empty() ? info.stem : data.name;
            if (data.timestamp > 0) info.timestamp = data.timestamp;
            info.sceneName = data.sceneName;
        }
        out.push_back(std::move(info));
    }
    std::sort(out.begin(), out.end(), [](const SaveInfo& a, const SaveInfo& b) {
        return a.timestamp != b.timestamp ? a.timestamp > b.timestamp : a.stem < b.stem;
    });
    return out;
}

const SaveInfo* NewestValidSave(const std::vector<SaveInfo>& saves) {
    for (const auto& s : saves) if (s.valid) return &s;
    return nullptr;
}

bool DeleteSave(const fs::Path& file, std::string* error) {
    if (fs::Extension(file) != "strsave") { if (error) *error = "refusing to delete non-save file"; return false; }
    if (!fs::Remove(file)) { if (error) *error = "cannot delete " + file.string(); return false; }
    return true;
}

SaveData CaptureSave(const Scene& scene, const std::string& displayName, const std::string& projectName,
                     const std::string& scenePathRelative) {
    SaveData s;
    s.name = displayName;
    s.timestamp = (int64_t)std::time(nullptr);
    s.projectName = projectName;
#ifdef STRATA_VERSION
    s.engineVersion = STRATA_VERSION;
#endif
    s.scenePath = scenePathRelative;
    s.sceneName = scene.name;
    s.scene = scene.ToJson();
    if (GameObject* p = scene.Find("Player")) {
        s.hasPlayer = true;
        s.playerPosition = p->transform.position;
        s.playerEuler = p->transform.euler;
    }
    if (GameObject* c = scene.FindPrimaryCamera()) {
        s.hasCamera = true;
        s.cameraPosition = c->transform.position;
        s.cameraEuler = c->transform.euler;
    }
    return s;
}

void ApplySavedPlayerPose(Scene& scene, const SaveData& s) {
    if (s.hasPlayer)
        if (GameObject* p = scene.Find("Player")) {
            p->transform.position = s.playerPosition;
            p->transform.euler = s.playerEuler;
        }
    if (s.hasCamera)
        if (GameObject* c = scene.FindPrimaryCamera())
            if (!scene.Find("Player") || c != scene.Find("Player")) {
                // Only restore standalone cameras; a camera parented to the player follows it.
                if (!c->transform.parent) {
                    c->transform.position = s.cameraPosition;
                    c->transform.euler = s.cameraEuler;
                }
            }
}

bool ApplySave(Scene& scene, const SaveData& s, std::string* error) {
    if (!scene.FromJson(s.scene, error)) return false;
    ApplySavedPlayerPose(scene, s);
    return true;
}

std::string FormatSaveTimestamp(int64_t t) {
    if (t <= 0) return "unknown time";
    std::time_t tt = (std::time_t)t;
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &tt);
#else
    localtime_r(&tt, &tmv);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M", &tmv);
    return buf;
}

} // namespace strata
