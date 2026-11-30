// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Components/Component.h"
#include <cstring>

namespace strata {

static const char* kNames[] = {"MeshRenderer", "Camera",      "Light",  "Rigidbody",
                               "BoxCollider",  "SphereCollider", "AudioSource", "Script"};

const char* ComponentTypeName(ComponentType t) { return kNames[(int)t]; }

bool ComponentTypeFromName(const std::string& name, ComponentType& out) {
    for (int i = 0; i < 8; ++i)
        if (name == kNames[i]) { out = (ComponentType)i; return true; }
    return false;
}

std::unique_ptr<Component> CreateComponent(ComponentType t) {
    switch (t) {
    case ComponentType::MeshRenderer: return std::make_unique<MeshRenderer>();
    case ComponentType::Camera: return std::make_unique<CameraComponent>();
    case ComponentType::Light: return std::make_unique<LightComponent>();
    case ComponentType::Rigidbody: return std::make_unique<Rigidbody>();
    case ComponentType::BoxCollider: return std::make_unique<BoxCollider>();
    case ComponentType::SphereCollider: return std::make_unique<SphereCollider>();
    case ComponentType::AudioSource: return std::make_unique<AudioSource>();
    case ComponentType::Script: return std::make_unique<ScriptComponent>();
    }
    return nullptr;
}

// Clone copies value state only; runtime handles are reset.
#define STRATA_CLONE(T) \
    std::unique_ptr<Component> T::Clone() const { return std::make_unique<T>(*this); }

STRATA_CLONE(MeshRenderer)
STRATA_CLONE(CameraComponent)
STRATA_CLONE(LightComponent)
STRATA_CLONE(Rigidbody)
STRATA_CLONE(BoxCollider)
STRATA_CLONE(SphereCollider)

std::unique_ptr<Component> AudioSource::Clone() const {
    auto c = std::make_unique<AudioSource>(*this);
    c->runtimeSource = 0;
    return c;
}
std::unique_ptr<Component> ScriptComponent::Clone() const {
    auto c = std::make_unique<ScriptComponent>(*this);
    c->runtimeEnvRef = -1;
    c->failed = false;
    c->lastError.clear();
    return c;
}

// --- MeshRenderer -----------------------------------------------------------
Json MeshRenderer::ToJson() const {
    Json j;
    j["mesh"] = meshPath;
    j["castShadows"] = castShadows;
    j["receiveShadows"] = receiveShadows;
    j["albedo"] = strata::ToJson(material.albedo);
    j["emissive"] = strata::ToJson(material.emissive);
    j["specular"] = material.specular;
    j["shininess"] = material.shininess;
    j["uvScale"] = material.uvScale;
    j["texture"] = material.texturePath;
    return j;
}
void MeshRenderer::FromJson(const Json& j) {
    meshPath = GetOr<std::string>(j, "mesh", "builtin:cube");
    castShadows = GetOr(j, "castShadows", true);
    receiveShadows = GetOr(j, "receiveShadows", true);
    material.albedo = GetVec3(j, "albedo", material.albedo);
    material.emissive = GetVec3(j, "emissive", material.emissive);
    material.specular = GetOr(j, "specular", 0.3f);
    material.shininess = GetOr(j, "shininess", 32.0f);
    material.uvScale = GetOr(j, "uvScale", 1.0f);
    material.texturePath = GetOr<std::string>(j, "texture", "");
}

// --- Camera -----------------------------------------------------------------
Json CameraComponent::ToJson() const {
    return Json{{"fov", fovDeg}, {"near", nearZ}, {"far", farZ}, {"orthographic", orthographic},
                {"orthoSize", orthoSize}, {"primary", primary}};
}
void CameraComponent::FromJson(const Json& j) {
    fovDeg = GetOr(j, "fov", 60.0f);
    nearZ = GetOr(j, "near", 0.1f);
    farZ = GetOr(j, "far", 500.0f);
    orthographic = GetOr(j, "orthographic", false);
    orthoSize = GetOr(j, "orthoSize", 5.0f);
    primary = GetOr(j, "primary", true);
}

// --- Light ------------------------------------------------------------------
Json LightComponent::ToJson() const {
    return Json{{"lightType", (int)lightType}, {"color", strata::ToJson(color)}, {"intensity", intensity},
                {"range", range}, {"spotAngle", spotAngleDeg}, {"castShadows", castShadows}};
}
void LightComponent::FromJson(const Json& j) {
    lightType = (LightType)Clamp(GetOr(j, "lightType", 1), 0, 2);
    color = GetVec3(j, "color", Vec3(1, 1, 1));
    intensity = GetOr(j, "intensity", 1.0f);
    range = GetOr(j, "range", 12.0f);
    spotAngleDeg = GetOr(j, "spotAngle", 40.0f);
    castShadows = GetOr(j, "castShadows", false);
}

// --- Rigidbody --------------------------------------------------------------
Json Rigidbody::ToJson() const {
    return Json{{"mass", mass}, {"static", isStatic}, {"useGravity", useGravity}, {"drag", drag},
                {"restitution", restitution}, {"friction", friction}, {"mask", collisionMask}};
}
void Rigidbody::FromJson(const Json& j) {
    mass = GetOr(j, "mass", 1.0f);
    isStatic = GetOr(j, "static", false);
    useGravity = GetOr(j, "useGravity", true);
    drag = GetOr(j, "drag", 0.05f);
    restitution = GetOr(j, "restitution", 0.3f);
    friction = GetOr(j, "friction", 0.4f);
    collisionMask = GetOr<uint32_t>(j, "mask", 0xFFFFFFFFu);
}

// --- Colliders --------------------------------------------------------------
Json BoxCollider::ToJson() const {
    return Json{{"center", strata::ToJson(center)}, {"size", strata::ToJson(size)}, {"trigger", isTrigger}};
}
void BoxCollider::FromJson(const Json& j) {
    center = GetVec3(j, "center");
    size = GetVec3(j, "size", Vec3(1, 1, 1));
    isTrigger = GetOr(j, "trigger", false);
}
Json SphereCollider::ToJson() const {
    return Json{{"center", strata::ToJson(center)}, {"radius", radius}, {"trigger", isTrigger}};
}
void SphereCollider::FromJson(const Json& j) {
    center = GetVec3(j, "center");
    radius = GetOr(j, "radius", 0.5f);
    isTrigger = GetOr(j, "trigger", false);
}

// --- AudioSource ------------------------------------------------------------
Json AudioSource::ToJson() const {
    return Json{{"clip", clipPath}, {"volume", volume}, {"pitch", pitch}, {"loop", loop},
                {"playOnAwake", playOnAwake}, {"spatial", spatial}, {"minDistance", minDistance},
                {"maxDistance", maxDistance}};
}
void AudioSource::FromJson(const Json& j) {
    clipPath = GetOr<std::string>(j, "clip", "");
    volume = GetOr(j, "volume", 1.0f);
    pitch = GetOr(j, "pitch", 1.0f);
    loop = GetOr(j, "loop", false);
    playOnAwake = GetOr(j, "playOnAwake", true);
    spatial = GetOr(j, "spatial", true);
    minDistance = GetOr(j, "minDistance", 1.0f);
    maxDistance = GetOr(j, "maxDistance", 25.0f);
}

// --- Script -----------------------------------------------------------------
Json ScriptComponent::ToJson() const { return Json{{"script", scriptPath}}; }
void ScriptComponent::FromJson(const Json& j) { scriptPath = GetOr<std::string>(j, "script", ""); }

} // namespace strata
