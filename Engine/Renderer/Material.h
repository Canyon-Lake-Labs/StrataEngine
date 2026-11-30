// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"
#include <string>

namespace strata {

class Texture;

struct Material {
    Vec3 albedo = {0.8f, 0.8f, 0.8f};
    Vec3 emissive = {0, 0, 0};
    float specular = 0.3f;        // legacy fallback
    float shininess = 32.0f;      // legacy fallback
    float metallic = 0.0f;        // Source 2 / PBR-style metalness
    float roughness = 0.6f;       // 0 mirror, 1 rough
    float uvScale = 1.0f;
    std::string texturePath;      // empty => none (white); "checker" => procedural checker
    Texture* texture = nullptr;   // resolved by the renderer / asset manager (not owned)
};

} // namespace strata
