// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Components/Component.h"
#include "Core/FileSystem.h"
#include <string>

namespace strata {

class Scene;

// .strweapon: a project asset holding one weapon definition (stats, viewmodel
// transform, fire animation). Plain JSON:
//   { "format": "strweapon", "version": 1, "name": "...", "kind": "hitscan", ... }
// Weapons in scenes reference it through WeaponComponent::weaponAssetPath.
constexpr int kWeaponAssetVersion = 1;

const char* WeaponKindToken(WeaponKind k);
bool ParseWeaponKind(const std::string& token, WeaponKind& out);

Json WeaponAssetToJson(const WeaponComponent& w, const std::string& name = "");
// Applies a definition onto `w` (asset path and runtime state are preserved).
bool WeaponAssetApplyJson(WeaponComponent& w, const Json& j, std::string* error = nullptr);

bool SaveWeaponAsset(const fs::Path& file, const WeaponComponent& w, std::string* error = nullptr);
// Loads into `w`; on failure `w` is left untouched.
bool LoadWeaponAsset(const fs::Path& file, WeaponComponent& w, std::string* error = nullptr);

// Re-reads w.weaponAssetPath (project-relative, via AssetManager). A missing or
// invalid asset keeps the cached scene values and returns false.
bool ResolveWeaponAsset(WeaponComponent& w, std::string* error = nullptr);
// Resolves every weapon in the scene; returns how many applied successfully.
int ResolveSceneWeapons(Scene& scene);

} // namespace strata
