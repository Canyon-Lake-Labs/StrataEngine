// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Renderer/MaterialAsset.h"
#include "Core/FileSystem.h"
#include <algorithm>
#include <cmath>

namespace strata {

namespace {
float Clamp01(float v) { return std::min(1.0f, std::max(0.0f, v)); }
}

Json ParamsToJson(const MaterialParams& p) {
    Json j;
    j["albedo"] = ToJson(p.albedo);
    j["emissive"] = ToJson(p.emissive);
    j["metallic"] = p.metallic;
    j["roughness"] = p.roughness;
    j["opacity"] = p.opacity;
    j["aoStrength"] = p.aoStrength;
    j["heightScale"] = p.heightScale;
    j["normalStrength"] = p.normalStrength;
    j["uvScale"] = p.uvScale;
    j["uvOffset"] = ToJson(p.uvOffset);
    j["albedoMap"] = p.albedoMap;
    j["normalMap"] = p.normalMap;
    j["roughnessMap"] = p.roughnessMap;
    j["metallicMap"] = p.metallicMap;
    j["emissiveMap"] = p.emissiveMap;
    j["aoMap"] = p.aoMap;
    j["heightMap"] = p.heightMap;
    j["opacityMap"] = p.opacityMap;
    return j;
}

MaterialParams ParamsFromJson(const Json& j, const MaterialParams& d) {
    MaterialParams p = d;
    if (!j.is_object()) return p;
    p.albedo = GetVec3(j, "albedo", d.albedo);
    p.emissive = GetVec3(j, "emissive", d.emissive);
    p.metallic = Clamp01(GetOr(j, "metallic", d.metallic));
    p.roughness = Clamp01(GetOr(j, "roughness", d.roughness));
    p.opacity = Clamp01(GetOr(j, "opacity", d.opacity));
    p.aoStrength = Clamp01(GetOr(j, "aoStrength", d.aoStrength));
    p.heightScale = std::max(0.0f, GetOr(j, "heightScale", d.heightScale));
    p.normalStrength = std::max(0.0f, GetOr(j, "normalStrength", d.normalStrength));
    p.uvScale = GetOr(j, "uvScale", d.uvScale);
    auto it = j.find("uvOffset");
    if (it != j.end() && it->is_array() && it->size() >= 2)
        p.uvOffset = {(*it)[0].get<float>(), (*it)[1].get<float>()};
    p.albedoMap = GetOr<std::string>(j, "albedoMap", d.albedoMap);
    p.normalMap = GetOr<std::string>(j, "normalMap", d.normalMap);
    p.roughnessMap = GetOr<std::string>(j, "roughnessMap", d.roughnessMap);
    p.metallicMap = GetOr<std::string>(j, "metallicMap", d.metallicMap);
    p.emissiveMap = GetOr<std::string>(j, "emissiveMap", d.emissiveMap);
    p.aoMap = GetOr<std::string>(j, "aoMap", d.aoMap);
    p.heightMap = GetOr<std::string>(j, "heightMap", d.heightMap);
    p.opacityMap = GetOr<std::string>(j, "opacityMap", d.opacityMap);
    return p;
}

MaterialParams MaterialAsset::Resolve(int variant) const {
    if (variant < 0 || variant >= (int)variants.size()) return base;
    Json merged = ParamsToJson(base);
    for (auto it = variants[variant].overrides.begin(); it != variants[variant].overrides.end(); ++it)
        merged[it.key()] = it.value();
    return ParamsFromJson(merged, base);
}

void MaterialAsset::AddVariantFrom(const std::string& variantName, const MaterialParams& edited) {
    Json b = ParamsToJson(base), e = ParamsToJson(edited);
    MaterialVariant v; v.name = variantName;
    for (auto it = e.begin(); it != e.end(); ++it)
        if (b[it.key()] != it.value()) v.overrides[it.key()] = it.value();
    variants.push_back(std::move(v));
}

Json MaterialAssetToJson(const MaterialAsset& a) {
    Json j;
    j["format"] = "stratamaterial";
    j["version"] = 1;
    j["name"] = a.name;
    j["base"] = ParamsToJson(a.base);
    Json vs = Json::array();
    for (const auto& v : a.variants) vs.push_back(Json{{"name", v.name}, {"overrides", v.overrides}});
    j["variants"] = vs;
    return j;
}

MaterialAsset MaterialAssetFromJson(const Json& j) {
    MaterialAsset a;
    if (!j.is_object()) return a;
    a.name = GetOr<std::string>(j, "name", "Material");
    auto b = j.find("base");
    if (b != j.end()) a.base = ParamsFromJson(*b);
    auto vs = j.find("variants");
    if (vs != j.end() && vs->is_array())
        for (const auto& v : *vs) {
            if (!v.is_object()) continue;
            MaterialVariant mv;
            mv.name = GetOr<std::string>(v, "name", "Variant");
            auto o = v.find("overrides");
            if (o != v.end() && o->is_object()) mv.overrides = *o;
            a.variants.push_back(std::move(mv));
        }
    return a;
}

bool SaveMaterialAsset(const std::string& path, const MaterialAsset& a) {
    return fs::WriteText(path, MaterialAssetToJson(a).dump(2));
}

bool LoadMaterialAsset(const std::string& path, MaterialAsset& out) {
    std::string t = fs::ReadText(path);
    if (t.empty()) return false;
    Json j = Json::parse(t, nullptr, false);
    if (j.is_discarded() || !j.is_object() || GetOr<std::string>(j, "format", "") != "strata" "material") return false;
    out = MaterialAssetFromJson(j);
    return true;
}

void ApplyToMaterial(const MaterialParams& p, Material& m) {
    m.albedo = p.albedo;
    m.emissive = p.emissive;
    m.metallic = p.metallic;
    m.roughness = p.roughness;
    m.uvScale = p.uvScale;
    if (m.texturePath != p.albedoMap) { m.texturePath = p.albedoMap; m.texture = nullptr; }
}

MaterialParams ParamsFromMaterial(const Material& m) {
    MaterialParams p;
    p.albedo = m.albedo; p.emissive = m.emissive;
    p.metallic = m.metallic; p.roughness = m.roughness;
    p.uvScale = m.uvScale; p.albedoMap = m.texturePath;
    return p;
}

const std::vector<MaterialPreset>& MaterialPresets() {
    static const std::vector<MaterialPreset> t = [] {
        std::vector<MaterialPreset> v;
        auto add = [&](const char* n, Vec3 a, float m, float r, Vec3 e = {0, 0, 0}, float op = 1.0f) {
            MaterialParams p; p.albedo = a; p.metallic = m; p.roughness = r; p.emissive = e; p.opacity = op;
            v.push_back({n, p});
        };
        add("Default", {0.8f, 0.8f, 0.8f}, 0.0f, 0.6f);
        add("Gold", {1.0f, 0.77f, 0.34f}, 1.0f, 0.25f);
        add("Silver", {0.97f, 0.96f, 0.91f}, 1.0f, 0.2f);
        add("Copper", {0.95f, 0.64f, 0.54f}, 1.0f, 0.3f);
        add("Brushed Steel", {0.56f, 0.57f, 0.58f}, 1.0f, 0.45f);
        add("Plastic", {0.8f, 0.1f, 0.1f}, 0.0f, 0.35f);
        add("Rubber", {0.05f, 0.05f, 0.05f}, 0.0f, 0.9f);
        add("Concrete", {0.5f, 0.5f, 0.48f}, 0.0f, 0.95f);
        add("Wood", {0.45f, 0.29f, 0.15f}, 0.0f, 0.7f);
        add("Glass", {0.85f, 0.95f, 1.0f}, 0.0f, 0.05f, {0, 0, 0}, 0.3f);
        add("Neon", {0.05f, 0.05f, 0.05f}, 0.0f, 0.4f, {0.1f, 1.2f, 1.0f});
        add("Lava", {0.15f, 0.02f, 0.0f}, 0.0f, 0.8f, {1.6f, 0.35f, 0.05f});
        return v;
    }();
    return t;
}

std::vector<uint8_t> RenderMaterialPreview(const MaterialParams& p, int size) {
    size = std::max(8, size);
    std::vector<uint8_t> px((size_t)size * size * 4, 255);
    const Vec3 L = Normalize(Vec3{-0.5f, 0.7f, 0.6f});
    const float rough = std::max(0.04f, p.roughness);
    const float shin = 2.0f / (rough * rough) - 2.0f;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            float u = ((x + 0.5f) / size) * 2.0f - 1.0f, v = 1.0f - ((y + 0.5f) / size) * 2.0f;
            bool checker = (((x * 8) / size) + ((y * 8) / size)) & 1;
            Vec3 bg = checker ? Vec3{0.30f, 0.30f, 0.32f} : Vec3{0.20f, 0.20f, 0.22f};
            Vec3 c = bg;
            float r2 = u * u + v * v;
            if (r2 <= 0.81f) {
                float rad = 0.9f;
                Vec3 n{u / rad, v / rad, std::sqrt(std::max(0.0f, 1.0f - r2 / (rad * rad)))};
                float ndl = std::max(0.0f, Dot(n, L));
                Vec3 h = Normalize(L + Vec3{0, 0, 1});
                float spec = std::pow(std::max(0.0f, Dot(n, h)), shin) * (1.0f - rough * 0.5f);
                float ao = 1.0f - p.aoStrength * 0.35f * (1.0f - n.z);
                Vec3 diffuse = p.albedo * (1.0f - p.metallic);
                Vec3 f0 = Vec3{0.04f, 0.04f, 0.04f} * (1.0f - p.metallic) + p.albedo * p.metallic;
                Vec3 lit = diffuse * (0.15f + 0.85f * ndl) * ao + f0 * spec + p.emissive;
                c = bg * (1.0f - p.opacity) + lit * p.opacity;
            }
            // Gamma for display.
            auto enc = [](float f) { return (uint8_t)(std::pow(Clamp01(f), 1.0f / 2.2f) * 255.0f + 0.5f); };
            size_t i = ((size_t)y * size + x) * 4;
            px[i] = enc(c.x); px[i + 1] = enc(c.y); px[i + 2] = enc(c.z); px[i + 3] = 255;
        }
    return px;
}

} // namespace strata
