// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Assets/WeaponAsset.h"
#include "Assets/AssetManager.h"
#include "Core/Log.h"
#include "Scene/Scene.h"

namespace strata {

const char* WeaponKindToken(WeaponKind k) {
    switch (k) {
    case WeaponKind::Hitscan: return "hitscan";
    case WeaponKind::Projectile: return "projectile";
    case WeaponKind::PhysicsGun: return "physicsGun";
    case WeaponKind::Melee: return "melee";
    }
    return "hitscan";
}

bool ParseWeaponKind(const std::string& t, WeaponKind& out) {
    if (t == "hitscan") out = WeaponKind::Hitscan;
    else if (t == "projectile") out = WeaponKind::Projectile;
    else if (t == "physicsGun") out = WeaponKind::PhysicsGun;
    else if (t == "melee") out = WeaponKind::Melee;
    else return false;
    return true;
}

Json WeaponAssetToJson(const WeaponComponent& w, const std::string& name) {
    Json j = w.ToJson();
    j.erase("weaponAsset");
    j["kind"] = WeaponKindToken(w.kind);
    Json out = Json::object();
    out["format"] = "strweapon";
    out["version"] = kWeaponAssetVersion;
    out["name"] = name.empty() ? w.printName : name;
    for (auto it = j.begin(); it != j.end(); ++it) out[it.key()] = it.value();
    return out;
}

bool WeaponAssetApplyJson(WeaponComponent& w, const Json& in, std::string* error) {
    if (!in.is_object() || GetOr<std::string>(in, "format", "") != "strweapon") {
        if (error) *error = "not a strweapon definition";
        return false;
    }
    if (GetOr(in, "version", 0) > kWeaponAssetVersion) {
        if (error) *error = "strweapon version is newer than this engine supports";
        return false;
    }
    Json j = in;
    if (j.contains("kind")) {
        if (j["kind"].is_string()) {
            WeaponKind k;
            if (!ParseWeaponKind(j["kind"].get<std::string>(), k)) {
                if (error) *error = "unknown weapon kind '" + j["kind"].get<std::string>() + "'";
                return false;
            }
            j["kind"] = (int)k;
        } else if (!j["kind"].is_number_integer()) {
            if (error) *error = "weapon kind must be a string";
            return false;
        }
    }
    if (j.contains("name") && j["name"].is_string() && !j.contains("printName")) j["printName"] = j["name"];
    WeaponComponent tmp;
    try {
        tmp.FromJson(j);
    } catch (const std::exception& e) {
        if (error) *error = std::string("invalid weapon field: ") + e.what();
        return false;
    }
    tmp.weaponAssetPath = w.weaponAssetPath;
    tmp.owner = w.owner;
    tmp.enabled = w.enabled;
    tmp.ammoInClip = tmp.defaultClip;
    w = tmp;
    return true;
}

bool SaveWeaponAsset(const fs::Path& file, const WeaponComponent& w, std::string* error) {
    if (!fs::WriteText(file, WeaponAssetToJson(w).dump(2) + "\n")) {
        if (error) *error = "could not write " + file.string();
        return false;
    }
    return true;
}

bool LoadWeaponAsset(const fs::Path& file, WeaponComponent& w, std::string* error) {
    if (!fs::Exists(file)) {
        if (error) *error = "file not found: " + file.string();
        return false;
    }
    Json j = Json::parse(fs::ReadText(file), nullptr, false);
    if (j.is_discarded()) {
        if (error) *error = "invalid JSON in " + file.string();
        return false;
    }
    return WeaponAssetApplyJson(w, j, error);
}

bool ResolveWeaponAsset(WeaponComponent& w, std::string* error) {
    if (w.weaponAssetPath.empty()) return false;
    fs::Path file = AssetManager::Get().Resolve(w.weaponAssetPath);
    std::string err;
    if (!LoadWeaponAsset(file, w, &err)) {
        if (error) *error = err;
        STRATA_WARN("weapon asset '{}' not applied ({}); using cached scene values", w.weaponAssetPath, err);
        return false;
    }
    return true;
}

int ResolveSceneWeapons(Scene& scene) {
    int applied = 0;
    for (auto& o : scene.Objects())
        for (auto& c : o->components)   // an object may carry several weapons
            if (auto* w = dynamic_cast<WeaponComponent*>(c.get()))
                if (ResolveWeaponAsset(*w)) ++applied;
    return applied;
}

} // namespace strata
