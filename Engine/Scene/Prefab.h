// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Prefabs: a saved copy of an object subtree (.strprefab). Instancing is a
// plain copy with fresh UUIDs; there is no live link back to the file.
#pragma once

#include "Scene/Scene.h"

namespace strata {

constexpr int kPrefabVersion = 1;

// {"format":"strprefab","version":1,"name":...,"objects":[...]}
Json PrefabToJson(const Scene& scene, const GameObject* root);
bool SavePrefab(const Scene& scene, const GameObject* root, const std::string& path, std::string* error = nullptr);

// Creates the prefab's objects in `scene` (new UUIDs). Returns the root or null.
GameObject* InstantiatePrefabJson(Scene& scene, const Json& prefab, GameObject* parent = nullptr,
                                  std::string* error = nullptr);
GameObject* InstantiatePrefabFile(Scene& scene, const std::string& path, GameObject* parent = nullptr,
                                  std::string* error = nullptr);

// Strips characters that are unsafe in a file name; never returns empty.
std::string SanitizePrefabName(const std::string& name);

} // namespace strata
