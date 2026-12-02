// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Material asset (.strmat): PBR parameters, texture slots, presets, variants and a CPU preview.
// Pure logic - no GL context needed.
#pragma once

#include "Core/Json.h"
#include "Core/Math.h"
#include "Renderer/Material.h"
#include <cstdint>
#include <string>
#include <vector>

namespace strata {

struct MaterialParams {
    Vec3 albedo{0.8f, 0.8f, 0.8f};
    Vec3 emissive{0, 0, 0};
    float metallic = 0.0f, roughness = 0.6f, opacity = 1.0f;
    float aoStrength = 1.0f, heightScale = 0.05f, normalStrength = 1.0f;
    float uvScale = 1.0f;
    Vec2 uvOffset{0, 0};
    // Texture slots (project-relative paths, empty = none).
    std::string albedoMap, normalMap, roughnessMap, metallicMap, emissiveMap, aoMap, heightMap, opacityMap;
};

// A variant stores only the keys it overrides (same key names as the base JSON).
struct MaterialVariant { std::string name; Json overrides = Json::object(); };

struct MaterialAsset {
    std::string name = "Material";
    MaterialParams base;
    std::vector<MaterialVariant> variants;

    // variant < 0 (or out of range) resolves to the base.
    MaterialParams Resolve(int variant) const;
    // Copies the current resolved params into a new variant that overrides only what differs from base.
    void AddVariantFrom(const std::string& variantName, const MaterialParams& edited);
};

Json ParamsToJson(const MaterialParams& p);
MaterialParams ParamsFromJson(const Json& j, const MaterialParams& defaults = {});
Json MaterialAssetToJson(const MaterialAsset& a);
MaterialAsset MaterialAssetFromJson(const Json& j);
bool SaveMaterialAsset(const std::string& path, const MaterialAsset& a);
bool LoadMaterialAsset(const std::string& path, MaterialAsset& out);

// Fills the renderer-facing Material with what the lit shader currently consumes
// (albedo, emissive, metallic, roughness, uvScale, albedo texture path).
void ApplyToMaterial(const MaterialParams& p, Material& m);
MaterialParams ParamsFromMaterial(const Material& m);

struct MaterialPreset { const char* name; MaterialParams params; };
const std::vector<MaterialPreset>& MaterialPresets();

// Shaded sphere on a checker backdrop (Lambert + GGX-ish highlight, emission, opacity), RGBA8, size*size.
std::vector<uint8_t> RenderMaterialPreview(const MaterialParams& p, int size);

} // namespace strata
