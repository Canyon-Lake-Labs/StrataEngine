// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Components/Component.h"
#include "Renderer/Mesh.h"
#include <cstring>
#include <cmath>
#include <algorithm>

namespace strata {

static const char* kNames[] = {"MeshRenderer", "Camera",      "Light",  "Rigidbody",
                               "BoxCollider",  "SphereCollider", "AudioSource", "Script",
                               "Weapon", "Menu", "Entity I/O", "Displacement", "MeshCollider", "Joint", "ParticleEmitter", "Animator",
                               "CharacterController"};

const char* ComponentTypeName(ComponentType t) {
    int i = (int)t;
    return (i >= 0 && i < (int)ComponentType::Count) ? kNames[i] : "Unknown";
}

bool ComponentTypeFromName(const std::string& name, ComponentType& out) {
    for (int i = 0; i < (int)ComponentType::Count; ++i)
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
    case ComponentType::Weapon: return std::make_unique<WeaponComponent>();
    case ComponentType::Menu: return std::make_unique<MenuComponent>();
    case ComponentType::EntityIO: return std::make_unique<EntityIOComponent>();
    case ComponentType::Displacement: return std::make_unique<DisplacementComponent>();
    case ComponentType::MeshCollider: return std::make_unique<MeshCollider>();
    case ComponentType::Joint: return std::make_unique<Joint>();
    case ComponentType::ParticleEmitter: return std::make_unique<ParticleEmitter>();
    case ComponentType::Animator: return std::make_unique<Animator>();
    case ComponentType::CharacterController: return std::make_unique<CharacterController>();
    case ComponentType::Count: break;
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
STRATA_CLONE(MeshCollider)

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
DisplacementComponent::DisplacementComponent() = default;
DisplacementComponent::~DisplacementComponent() = default;
std::unique_ptr<Component> DisplacementComponent::Clone() const {
    auto c = std::make_unique<DisplacementComponent>(*this);
    c->mesh.reset();
    c->dirty = true;
    return c;
}

std::unique_ptr<Component> EntityIOComponent::Clone() const {
    auto c = std::make_unique<EntityIOComponent>(*this);
    c->fired = false;
    return c;
}
std::unique_ptr<Component> MenuComponent::Clone() const {
    return std::make_unique<MenuComponent>(*this);
}
std::unique_ptr<Component> WeaponComponent::Clone() const {
    auto c = std::make_unique<WeaponComponent>(*this);
    c->cooldown = 0;
    c->runtimeKick = 0;
    c->reloading = false;
    c->reloadTimer = 0;
    c->ammoInClip = defaultClip;
    c->grabbed = UUID();
    c->grabbing = false;
    return c;
}

// --- MeshRenderer -----------------------------------------------------------
Json MeshRenderer::ToJson() const {
    Json j;
    j["mesh"] = meshPath;
    j["castShadows"] = castShadows;
    j["receiveShadows"] = receiveShadows;
    j["doubleSided"] = doubleSided;
    j["albedo"] = strata::ToJson(material.albedo);
    j["emissive"] = strata::ToJson(material.emissive);
    j["specular"] = material.specular;
    j["shininess"] = material.shininess;
    j["metallic"] = material.metallic;
    j["roughness"] = material.roughness;
    j["uvScale"] = material.uvScale;
    j["texture"] = material.texturePath;
    return j;
}
void MeshRenderer::FromJson(const Json& j) {
    meshPath = GetOr<std::string>(j, "mesh", "builtin:cube");
    castShadows = GetOr(j, "castShadows", true);
    receiveShadows = GetOr(j, "receiveShadows", true);
    doubleSided = GetOr(j, "doubleSided", false);
    material.albedo = GetVec3(j, "albedo", material.albedo);
    material.emissive = GetVec3(j, "emissive", material.emissive);
    material.specular = GetOr(j, "specular", 0.3f);
    material.shininess = GetOr(j, "shininess", 32.0f);
    material.metallic = GetOr(j, "metallic", 0.0f);
    material.roughness = GetOr(j, "roughness", 0.6f);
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
    return Json{{"mass", mass}, {"static", isStatic}, {"useGravity", useGravity}, {"gravityScale", gravityScale}, {"drag", drag},
                {"restitution", restitution}, {"friction", friction}, {"angularDrag", angularDrag},
                {"lockRotation", lockRotation}, {"angularVelocity", strata::ToJson(angularVelocity)},
                {"mask", collisionMask}};
}
void Rigidbody::FromJson(const Json& j) {
    mass = GetOr(j, "mass", 1.0f);
    isStatic = GetOr(j, "static", false);
    useGravity = GetOr(j, "useGravity", true);
    gravityScale = GetOr(j, "gravityScale", 1.0f);
    drag = GetOr(j, "drag", 0.05f);
    restitution = GetOr(j, "restitution", 0.3f);
    friction = GetOr(j, "friction", 0.4f);
    angularDrag = GetOr(j, "angularDrag", 0.15f);
    lockRotation = GetOr(j, "lockRotation", false);
    angularVelocity = GetVec3(j, "angularVelocity", Vec3());
    collisionMask = GetOr<uint32_t>(j, "mask", 0xFFFFFFFFu);
}

// --- Joint ------------------------------------------------------------------
Json Joint::ToJson() const {
    return Json{{"type", (int)jointType}, {"connected", connected}, {"anchor", strata::ToJson(anchor)},
                {"axis", strata::ToJson(axis)}, {"limits", useLimits}, {"minAngle", minAngle}, {"maxAngle", maxAngle}};
}
void Joint::FromJson(const Json& j) {
    jointType = (JointType)Clamp(GetOr(j, "type", 1), 0, 2);
    connected = GetOr<std::string>(j, "connected", "");
    anchor = GetVec3(j, "anchor", Vec3());
    axis = GetVec3(j, "axis", Vec3(0, 1, 0));
    useLimits = GetOr(j, "limits", false);
    minAngle = GetOr(j, "minAngle", -45.0f);
    maxAngle = GetOr(j, "maxAngle", 45.0f);
}

std::unique_ptr<Component> Joint::Clone() const {
    auto c = std::make_unique<Joint>(*this);
    c->initialized = false;
    return c;
}

// --- ParticleEmitter --------------------------------------------------------
std::unique_ptr<Component> ParticleEmitter::Clone() const {
    auto c = std::make_unique<ParticleEmitter>(*this);
    c->particles.clear();
    c->playing = false;
    c->emitTimer = c->playTime = 0;
    return c;
}
Json ParticleEmitter::ToJson() const {
    return Json{{"rate", rate}, {"lifetime", lifetime}, {"speed", speed}, {"speedJitter", speedJitter},
                {"spread", spreadDeg}, {"gravity", gravity}, {"startSize", startSize}, {"endSize", endSize},
                {"startColor", strata::ToJson(startColor)}, {"endColor", strata::ToJson(endColor)},
                {"max", maxParticles}, {"loop", loop}, {"duration", duration}, {"playOnAwake", playOnAwake}};
}
void ParticleEmitter::FromJson(const Json& j) {
    rate = GetOr(j, "rate", 20.0f);
    lifetime = GetOr(j, "lifetime", 1.5f);
    speed = GetOr(j, "speed", 3.0f);
    speedJitter = GetOr(j, "speedJitter", 0.3f);
    spreadDeg = GetOr(j, "spread", 25.0f);
    gravity = GetOr(j, "gravity", -4.0f);
    startSize = GetOr(j, "startSize", 0.15f);
    endSize = GetOr(j, "endSize", 0.02f);
    startColor = GetVec3(j, "startColor", Vec3(1.0f, 0.8f, 0.2f));
    endColor = GetVec3(j, "endColor", Vec3(0.9f, 0.1f, 0.0f));
    maxParticles = Clamp(GetOr(j, "max", 200), 1, 5000);
    loop = GetOr(j, "loop", true);
    duration = GetOr(j, "duration", 2.0f);
    playOnAwake = GetOr(j, "playOnAwake", true);
}
float ParticleEmitter::Rand01() {
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;   // xorshift32: deterministic per emitter
    return (rng & 0xFFFFFF) / 16777216.0f;
}
void ParticleEmitter::Burst(int n, const Vec3& pos, const Quat& rot) {
    Vec3 fwd = rot.Forward(), up = std::fabs(fwd.y) < 0.99f ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
    Vec3 right = SafeNormalize(Cross(fwd, up), Vec3(1, 0, 0));
    up = Cross(right, fwd);
    for (int i = 0; i < n && (int)particles.size() < maxParticles; ++i) {
        float cone = Radians(spreadDeg) * std::sqrt(Rand01()), az = 6.2831853f * Rand01();
        Vec3 d = fwd * std::cos(cone) + (right * std::cos(az) + up * std::sin(az)) * std::sin(cone);
        Particle p;
        p.pos = pos;
        p.vel = d * (speed * (1.0f + speedJitter * (Rand01() * 2 - 1)));
        p.life = std::max(0.05f, lifetime * (0.8f + 0.4f * Rand01()));
        p.size = startSize;
        particles.push_back(p);
    }
}
void ParticleEmitter::Update(float dt, const Vec3& pos, const Quat& rot) {
    if (!(dt > 0)) return;
    for (auto& p : particles) {
        p.age += dt;
        p.vel.y += gravity * dt;
        p.pos += p.vel * dt;
        float t = Clamp(p.age / p.life, 0.0f, 1.0f);
        p.size = startSize + (endSize - startSize) * t;
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.age >= p.life; }),
                    particles.end());
    if (!playing) return;
    playTime += dt;
    if (!loop && playTime > duration) { playing = false; return; }
    emitTimer += dt * std::max(0.0f, rate);
    int n = (int)emitTimer;
    emitTimer -= (float)n;
    Burst(n, pos, rot);
}

// --- Animator ---------------------------------------------------------------
Json Animator::ToJson() const {
    Json ks = Json::array();
    for (auto& k : keys)
        ks.push_back(Json{{"t", k.time}, {"pos", strata::ToJson(k.position)}, {"rot", strata::ToJson(k.euler)},
                          {"scale", strata::ToJson(k.scale)}});
    return Json{{"keys", ks}, {"loop", loop}, {"pingPong", pingPong}, {"playOnAwake", playOnAwake},
                {"speed", speed}, {"smooth", smooth}};
}
void Animator::FromJson(const Json& j) {
    keys.clear();
    if (j.contains("keys") && j["keys"].is_array())
        for (auto& k : j["keys"]) {
            AnimKey a;
            a.time = GetOr(k, "t", 0.0f);
            a.position = GetVec3(k, "pos", Vec3());
            a.euler = GetVec3(k, "rot", Vec3());
            a.scale = GetVec3(k, "scale", Vec3(1, 1, 1));
            keys.push_back(a);
        }
    std::stable_sort(keys.begin(), keys.end(), [](const AnimKey& a, const AnimKey& b) { return a.time < b.time; });
    loop = GetOr(j, "loop", true);
    pingPong = GetOr(j, "pingPong", false);
    playOnAwake = GetOr(j, "playOnAwake", true);
    speed = GetOr(j, "speed", 1.0f);
    smooth = GetOr(j, "smooth", false);
}
std::unique_ptr<Component> Animator::Clone() const {
    auto c = std::make_unique<Animator>(*this);
    c->playing = false;
    c->time = 0;
    c->reversed = false;
    return c;
}
bool Animator::Evaluate(float t, Vec3& pos, Vec3& euler, Vec3& scale) const {
    if (keys.empty()) return false;
    if (t <= keys.front().time || keys.size() == 1) {
        pos = keys.front().position; euler = keys.front().euler; scale = keys.front().scale;
        return true;
    }
    if (t >= keys.back().time) {
        pos = keys.back().position; euler = keys.back().euler; scale = keys.back().scale;
        return true;
    }
    size_t i = 1;
    while (i < keys.size() - 1 && keys[i].time < t) ++i;
    const AnimKey &a = keys[i - 1], &b = keys[i];
    float span = b.time - a.time;
    float u = span > 1e-6f ? (t - a.time) / span : 1.0f;
    if (smooth) u = u * u * (3 - 2 * u);
    pos = a.position + (b.position - a.position) * u;
    euler = a.euler + (b.euler - a.euler) * u;
    scale = a.scale + (b.scale - a.scale) * u;
    return true;
}
void Animator::Advance(float dt) {
    if (!playing || keys.empty()) return;
    float len = Length();
    time += (reversed ? -dt : dt) * speed;
    if (len <= 1e-6f) { time = 0; return; }
    if (pingPong) {
        if (time >= len) {
            if (loop) { time = std::max(0.0f, 2 * len - time); reversed = true; } else { time = len; playing = false; }
        } else if (time <= 0) {
            if (loop) { time = std::min(len, -time); reversed = false; } else { time = 0; playing = false; }
        }
    } else if (time >= len) {
        if (loop) time = std::fmod(time, len); else { time = len; playing = false; }
    }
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
Json MeshCollider::ToJson() const {
    return Json{{"mesh", meshPath}, {"center", strata::ToJson(center)}, {"trigger", isTrigger}};
}
void MeshCollider::FromJson(const Json& j) {
    meshPath = GetOr<std::string>(j, "mesh", "builtin:cube");
    center = GetVec3(j, "center");
    isTrigger = GetOr(j, "trigger", false);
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

// --- Weapon -----------------------------------------------------------------
Json WeaponComponent::ToJson() const {
    return Json{
        {"weaponAsset", weaponAssetPath},
        {"printName", printName}, {"kind", (int)kind}, {"viewModel", viewModelPath},
        {"worldModel", worldModelPath}, {"slot", slot}, {"automatic", automatic},
        {"cycleTime", cycleTime}, {"damage", damage}, {"range", range},
        {"spread", spreadDeg}, {"pellets", pellets}, {"projectileSpeed", projectileSpeed},
        {"projectileRadius", projectileRadius}, {"projectileGravity", projectileGravity},
        {"impulse", impulse}, {"clipSize", clipSize}, {"defaultClip", defaultClip},
        {"reserveAmmo", reserveAmmo}, {"infiniteAmmo", infiniteAmmo},
        {"reloadTime", reloadTime}, {"recoil", recoil}, {"viewKick", viewKick},
        {"vmOffset", strata::ToJson(viewModelOffset)}, {"vmRotation", strata::ToJson(viewModelRotation)},
        {"vmScale", strata::ToJson(viewModelScale)}, {"vmFov", viewModelFov},
        {"prebuiltFire", usePrebuiltFire}, {"returnToNormal", returnToNormal},
        {"animationSpeed", animationSpeed}, {"returnSpeed", returnSpeed},
        {"returnDuration", returnDuration}, {"prebuiltRaise", prebuiltRaise},
        {"prebuiltDuration", prebuiltDuration},
        {"fireStages", [&] {
            Json arr = Json::array();
            for (const auto& s : fireStages) {
                arr.push_back(Json{{"name", s.name}, {"offset", strata::ToJson(s.offset)},
                                   {"rotation", strata::ToJson(s.rotation)}, {"scale", strata::ToJson(s.scale)},
                                   {"duration", s.duration}, {"nearT", s.nearT}});
            }
            return arr;
        }()},
        {"muzzle", strata::ToJson(muzzleOffset)}, {"grabDistance", grabDistance},
        {"grabForce", grabForce}, {"grabDamping", grabDamping}, {"grabTorque", grabTorque},
        {"throwImpulse", throwImpulse},
        {"grabWhileHolding", grabWhileHolding}, {"beamColor", strata::ToJson(beamColor)},
        {"crosshair", crosshair}};
}
void WeaponComponent::FromJson(const Json& j) {
    weaponAssetPath = GetOr<std::string>(j, "weaponAsset", "");
    printName = GetOr<std::string>(j, "printName", "Rifle");
    kind = (WeaponKind)Clamp(GetOr(j, "kind", 0), 0, 3);
    viewModelPath = GetOr<std::string>(j, "viewModel", "builtin:viewmodel_rifle");
    worldModelPath = GetOr<std::string>(j, "worldModel", "");
    slot = GetOr(j, "slot", 1);
    automatic = GetOr(j, "automatic", true);
    cycleTime = GetOr(j, "cycleTime", 0.11f);
    damage = GetOr(j, "damage", 12.0f);
    range = GetOr(j, "range", 120.0f);
    spreadDeg = GetOr(j, "spread", 0.35f);
    pellets = GetOr(j, "pellets", 1);
    projectileSpeed = GetOr(j, "projectileSpeed", 35.0f);
    projectileRadius = GetOr(j, "projectileRadius", 0.12f);
    projectileGravity = GetOr(j, "projectileGravity", 1.0f);
    impulse = GetOr(j, "impulse", 9.0f);
    clipSize = GetOr(j, "clipSize", 30);
    defaultClip = GetOr(j, "defaultClip", clipSize);
    reserveAmmo = GetOr(j, "reserveAmmo", 90);
    infiniteAmmo = GetOr(j, "infiniteAmmo", false);
    reloadTime = GetOr(j, "reloadTime", 1.8f);
    recoil = GetOr(j, "recoil", 1.4f);
    viewKick = GetOr(j, "viewKick", 0.035f);
    viewModelOffset = GetVec3(j, "vmOffset", viewModelOffset);
    viewModelRotation = GetVec3(j, "vmRotation", viewModelRotation);
    viewModelScale = GetVec3(j, "vmScale", viewModelScale);
    viewModelFov = GetOr(j, "vmFov", 54.0f);
    usePrebuiltFire = GetOr(j, "prebuiltFire", true);
    returnToNormal = GetOr(j, "returnToNormal", true);
    animationSpeed = GetOr(j, "animationSpeed", 1.0f);
    returnSpeed = GetOr(j, "returnSpeed", 1.0f);
    returnDuration = GetOr(j, "returnDuration", 0.10f);
    prebuiltRaise = GetOr(j, "prebuiltRaise", 0.24f);
    prebuiltDuration = GetOr(j, "prebuiltDuration", 0.12f);
    fireStages.clear();
    if (j.contains("fireStages") && j["fireStages"].is_array()) {
        for (const auto& sj : j["fireStages"]) {
            ViewmodelStage s;
            s.name = GetOr<std::string>(sj, "name", "animation1");
            s.offset = GetVec3(sj, "offset");
            s.rotation = GetVec3(sj, "rotation");
            s.scale = GetVec3(sj, "scale", Vec3(1, 1, 1));
            s.duration = GetOr(sj, "duration", 0.08f);
            s.nearT = GetOr(sj, "nearT", 0.98f);
            fireStages.push_back(s);
        }
    }
    muzzleOffset = GetVec3(j, "muzzle", muzzleOffset);
    grabDistance = GetOr(j, "grabDistance", 9.0f);
    grabForce = GetOr(j, "grabForce", 1100.0f);
    grabDamping = GetOr(j, "grabDamping", 22.0f);
    grabTorque = GetOr(j, "grabTorque", 75.0f);
    throwImpulse = GetOr(j, "throwImpulse", 14.0f);
    grabWhileHolding = GetOr(j, "grabWhileHolding", true);
    beamColor = GetVec3(j, "beamColor", beamColor);
    crosshair = GetOr(j, "crosshair", true);
    ammoInClip = defaultClip;
}

// --- Displacement -----------------------------------------------------------
Json DisplacementComponent::ToJson() const {
    return Json{{"resolution", resolution}, {"sizeX", sizeX}, {"sizeZ", sizeZ},
                {"heightScale", heightScale}, {"heights", heights},
                {"albedo", strata::ToJson(material.albedo)}, {"metallic", material.metallic},
                {"roughness", material.roughness}};
}
void DisplacementComponent::FromJson(const Json& j) {
    resolution = Clamp(GetOr(j, "resolution", 17), 2, 257);
    sizeX = GetOr(j, "sizeX", 16.0f);
    sizeZ = GetOr(j, "sizeZ", 16.0f);
    heightScale = GetOr(j, "heightScale", 2.0f);
    material.albedo = GetVec3(j, "albedo", Vec3(0.42f, 0.47f, 0.36f));
    material.metallic = GetOr(j, "metallic", 0.0f);
    material.roughness = GetOr(j, "roughness", 0.9f);
    heights.clear();
    if (j.contains("heights") && j["heights"].is_array())
        for (const auto& h : j["heights"]) if (h.is_number()) heights.push_back(h.get<float>());
    dirty = true;
}
void DisplacementComponent::EnsureMesh() {
    if (!dirty && mesh) return;
    dirty = false;
    resolution = Clamp(resolution, 2, 257);
    const int n = resolution;
    if ((int)heights.size() != n * n) {
        heights.assign((size_t)n * n, 0.0f);
        for (int z = 0; z < n; ++z)
            for (int x = 0; x < n; ++x) {
                float u = (float)x / (n - 1), v = (float)z / (n - 1);
                heights[(size_t)z * n + x] = std::sin(u * 6.2831853f) * std::cos(v * 6.2831853f) * 0.5f;
            }
    }
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    verts.reserve((size_t)n * n);
    for (int z = 0; z < n; ++z) {
        for (int x = 0; x < n; ++x) {
            float u = (float)x / (n - 1), v = (float)z / (n - 1);
            float h = heights[(size_t)z * n + x] * heightScale;
            verts.push_back({{(u - 0.5f) * sizeX, h, (v - 0.5f) * sizeZ}, {0, 1, 0}, {u, v}});
        }
    }
    for (int z = 0; z < n - 1; ++z)
        for (int x = 0; x < n - 1; ++x) {
            uint32_t a = (uint32_t)(z * n + x), b = a + (uint32_t)n;
            idx.insert(idx.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    if (!mesh) mesh = std::make_shared<Mesh>();
    mesh->name = "builtin:displacement";
    mesh->SetData(std::move(verts), std::move(idx));
    mesh->RecomputeNormals();
}

// --- Entity I/O -------------------------------------------------------------
Json EntityIOComponent::ToJson() const {
    Json arr = Json::array();
    for (const auto& o : outputs)
        arr.push_back(Json{{"event", o.event}, {"target", o.target}, {"input", o.input},
                           {"parameter", o.parameter}, {"delay", o.delay}, {"once", o.once}});
    return Json{{"targetName", targetName}, {"trigger", trigger}, {"fireOnce", fireOnce},
                {"interactable", interactable}, {"useRange", useRange}, {"outputs", arr}};
}
void EntityIOComponent::FromJson(const Json& j) {
    targetName = GetOr<std::string>(j, "targetName", "");
    trigger = GetOr(j, "trigger", true);
    fireOnce = GetOr(j, "fireOnce", false);
    interactable = GetOr(j, "interactable", false);
    useRange = GetOr(j, "useRange", 3.0f);
    outputs.clear();
    if (j.contains("outputs") && j["outputs"].is_array()) {
        for (const auto& oj : j["outputs"]) {
            EntityOutput o;
            o.event = GetOr<std::string>(oj, "event", "OnStartTouch");
            o.target = GetOr<std::string>(oj, "target", "");
            o.input = GetOr<std::string>(oj, "input", "Enable");
            o.parameter = GetOr<std::string>(oj, "parameter", "");
            o.delay = GetOr(oj, "delay", 0.0f);
            o.once = GetOr(oj, "once", false);
            outputs.push_back(o);
        }
    }
    fired = false;
}

// --- Menu -------------------------------------------------------------------
Json MenuComponent::ToJson() const {
    Json arr = Json::array();
    for (const auto& b : buttons) arr.push_back(Json{{"label", b.label}, {"action", b.action}, {"argument", b.argument}});
    Json chapterArr = Json::array();
    for (const auto& b : chapters) chapterArr.push_back(Json{{"label", b.label}, {"action", b.action}, {"argument", b.argument}});
    return Json{{"useDefault", useDefault}, {"startOpen", startOpen}, {"title", title},
                {"subtitle", subtitle}, {"customScript", customScriptPath}, {"buttons", arr}, {"chapters", chapterArr}};
}
void MenuComponent::FromJson(const Json& j) {
    useDefault = GetOr(j, "useDefault", true);
    startOpen = GetOr(j, "startOpen", true);
    title = GetOr<std::string>(j, "title", "STRATA ENGINE");
    subtitle = GetOr<std::string>(j, "subtitle", "Canyon Lake Labs");
    customScriptPath = GetOr<std::string>(j, "customScript", "");
    buttons.clear();
    if (j.contains("buttons") && j["buttons"].is_array()) {
        for (const auto& bj : j["buttons"]) {
            MenuButton b;
            b.label = GetOr<std::string>(bj, "label", "Button");
            b.action = GetOr<std::string>(bj, "action", "resume");
            b.argument = GetOr<std::string>(bj, "argument", "");
            buttons.push_back(b);
        }
    }
    chapters.clear();
    if (j.contains("chapters") && j["chapters"].is_array()) {
        for (const auto& bj : j["chapters"]) {
            MenuButton b;
            b.label = GetOr<std::string>(bj, "label", "Chapter");
            b.action = GetOr<std::string>(bj, "action", "load_scene");
            b.argument = GetOr<std::string>(bj, "argument", "");
            chapters.push_back(b);
        }
    }
}

static const char* kCharacterModes[] = {"FirstPerson", "ThirdPerson", "TopDown", "FreeFly", "Spectator", "Custom"};

const char* CharacterModeName(CharacterMode m) {
    int i = (int)m;
    return (i >= 0 && i < (int)CharacterMode::Count) ? kCharacterModes[i] : "FirstPerson";
}

Json CharacterController::ToJson() const {
    return Json{{"mode", CharacterModeName(mode)}, {"readInput", readInput},
                {"walkSpeed", walkSpeed}, {"sprintSpeed", sprintSpeed}, {"crouchSpeed", crouchSpeed},
                {"acceleration", acceleration}, {"deceleration", deceleration},
                {"airAcceleration", airAcceleration}, {"groundFriction", groundFriction},
                {"airFriction", airFriction}, {"flySpeed", flySpeed},
                {"jumpHeight", jumpHeight}, {"gravity", gravity}, {"maxFallSpeed", maxFallSpeed},
                {"coyoteTime", coyoteTime}, {"jumpBuffer", jumpBuffer}, {"jumpCut", jumpCutMultiplier},
                {"maxAirJumps", maxAirJumps}, {"maxSlope", maxSlope}, {"stepHeight", stepHeight},
                {"snapDistance", snapDistance}, {"skinWidth", skinWidth},
                {"respawnOnFall", respawnOnFall}, {"fallResetY", fallResetY},
                {"radius", radius}, {"height", height}, {"center", strata::ToJson(center)},
                {"collisionMask", collisionMask}, {"mouseSensitivity", mouseSensitivity},
                {"minPitch", minPitch}, {"maxPitch", maxPitch}, {"lookSmoothing", lookSmoothing},
                {"eyeHeight", eyeHeight}, {"cameraOffset", strata::ToJson(cameraOffset)},
                {"topDownHeight", topDownHeight}, {"camera", cameraName},
                {"showDebug", showDebug}};
}

void CharacterController::FromJson(const Json& j) {
    std::string m = GetOr(j, "mode", std::string("FirstPerson"));
    mode = CharacterMode::FirstPerson;
    for (int i = 0; i < (int)CharacterMode::Count; ++i)
        if (m == kCharacterModes[i]) mode = (CharacterMode)i;
    readInput = GetOr(j, "readInput", true);
    walkSpeed = std::max(0.0f, GetOr(j, "walkSpeed", 4.5f));
    sprintSpeed = std::max(0.0f, GetOr(j, "sprintSpeed", 7.5f));
    crouchSpeed = std::max(0.0f, GetOr(j, "crouchSpeed", 2.2f));
    acceleration = std::max(0.0f, GetOr(j, "acceleration", 60.0f));
    deceleration = std::max(0.0f, GetOr(j, "deceleration", 50.0f));
    airAcceleration = std::max(0.0f, GetOr(j, "airAcceleration", 12.0f));
    groundFriction = std::max(0.0f, GetOr(j, "groundFriction", 8.0f));
    airFriction = std::max(0.0f, GetOr(j, "airFriction", 0.1f));
    flySpeed = std::max(0.0f, GetOr(j, "flySpeed", 10.0f));
    jumpHeight = std::max(0.0f, GetOr(j, "jumpHeight", 1.2f));
    gravity = std::max(0.0f, GetOr(j, "gravity", 22.0f));
    maxFallSpeed = std::max(0.1f, GetOr(j, "maxFallSpeed", 40.0f));
    coyoteTime = Clamp(GetOr(j, "coyoteTime", 0.12f), 0.0f, 1.0f);
    jumpBuffer = Clamp(GetOr(j, "jumpBuffer", 0.12f), 0.0f, 1.0f);
    jumpCutMultiplier = Clamp(GetOr(j, "jumpCut", 0.5f), 0.0f, 1.0f);
    maxAirJumps = Clamp(GetOr(j, "maxAirJumps", 0), 0, 8);
    maxSlope = Clamp(GetOr(j, "maxSlope", 50.0f), 0.0f, 89.0f);
    stepHeight = Clamp(GetOr(j, "stepHeight", 0.35f), 0.0f, 2.0f);
    snapDistance = Clamp(GetOr(j, "snapDistance", 0.3f), 0.0f, 2.0f);
    skinWidth = Clamp(GetOr(j, "skinWidth", 0.015f), 0.001f, 0.1f);
    respawnOnFall = GetOr(j, "respawnOnFall", true);
    fallResetY = GetOr(j, "fallResetY", -50.0f);
    radius = Clamp(GetOr(j, "radius", 0.35f), 0.05f, 5.0f);
    height = std::max(radius * 2.0f, GetOr(j, "height", 1.8f));
    center = GetVec3(j, "center", Vec3(0, height * 0.5f, 0));
    collisionMask = GetOr(j, "collisionMask", 0xFFFFFFFFu);
    mouseSensitivity = Clamp(GetOr(j, "mouseSensitivity", 0.12f), 0.001f, 5.0f);
    minPitch = Clamp(GetOr(j, "minPitch", -85.0f), -89.9f, 0.0f);
    maxPitch = Clamp(GetOr(j, "maxPitch", 85.0f), 0.0f, 89.9f);
    lookSmoothing = Clamp(GetOr(j, "lookSmoothing", 0.0f), 0.0f, 1.0f);
    eyeHeight = GetOr(j, "eyeHeight", 1.62f);
    cameraOffset = GetVec3(j, "cameraOffset", Vec3(0.0f, 0.4f, 4.0f));
    topDownHeight = std::max(1.0f, GetOr(j, "topDownHeight", 14.0f));
    cameraName = GetOr(j, "camera", std::string());
    showDebug = GetOr(j, "showDebug", false);
}

void CharacterController::ResetRuntime() {
    CharacterController fresh;
    velocity = Vec3(); yaw = pitch = targetYaw = targetPitch = 0;
    grounded = false; groundNormal = Vec3(0, 1, 0); slopeAngle = 0; groundObject = nullptr;
    hitWall = hitCeiling = steppedUp = snapped = false; contactCount = 0;
    inputDir = Vec3(); moveInput = Vec2(); sprintInput = crouchInput = jumpHeld = false; verticalInput = 0;
    timeSinceGrounded = fresh.timeSinceGrounded; timeSinceJumpPressed = fresh.timeSinceJumpPressed;
    airJumpsUsed = 0; jumping = false; initialized = false; accumulator = 0; lastStepDt = 0; lastSubsteps = 0;
    actualVelocity = lastPosition = probeStart = probeEnd = spawnPosition = Vec3();
}

std::unique_ptr<Component> CharacterController::Clone() const {
    auto c = std::make_unique<CharacterController>(*this);
    c->ResetRuntime();
    return c;
}

} // namespace strata
