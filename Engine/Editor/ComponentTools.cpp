// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/ComponentTools.h"
#include <algorithm>
#include <cctype>

namespace strata {

namespace {
std::string Low(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }

struct Info { ComponentType t; const char* aliases; const char* desc; };
const Info kInfo[] = {
    {ComponentType::MeshRenderer, "mesh renderer model material draw", "Draws a mesh with a material"},
    {ComponentType::Camera, "camera view", "Renders the scene from this object"},
    {ComponentType::Light, "light directional point spot lamp sun", "Directional, point or spot light"},
    {ComponentType::Rigidbody, "rigid body physics mass gravity static body", "Simulated or static physics body"},
    {ComponentType::BoxCollider, "collider box", "Box collision shape"},
    {ComponentType::SphereCollider, "collider sphere", "Sphere collision shape"},
    {ComponentType::AudioSource, "audio sound music speaker", "Plays an audio clip"},
    {ComponentType::Script, "script lua code logic", "Runs a Lua script"},
    {ComponentType::Weapon, "weapon gun melee", "Weapon with viewmodel and fire modes"},
    {ComponentType::Menu, "menu ui title screen", "Main menu definition"},
    {ComponentType::EntityIO, "entity io output input trigger logic", "Hammer-style outputs and inputs"},
    {ComponentType::Displacement, "displacement terrain heightmap", "Sculptable displacement surface"},
    {ComponentType::MeshCollider, "collider mesh", "Collision shape from a mesh"},
    {ComponentType::Joint, "joint hinge ball fixed constraint", "Physics constraint"},
    {ComponentType::ParticleEmitter, "particle emitter effects fx", "Emits particles"},
    {ComponentType::Animator, "animation animator keyframe player", "Plays keyframe animations"},
    {ComponentType::CharacterController, "character controller player movement capsule", "Capsule player movement"},
};
const Info* InfoFor(ComponentType t) {
    for (const auto& i : kInfo) if (i.t == t) return &i;
    return nullptr;
}
} // namespace

std::vector<ComponentType> SearchComponentTypes(const std::string& query) {
    std::string q = Low(query);
    while (!q.empty() && q.back() == ' ') q.pop_back();
    while (!q.empty() && q.front() == ' ') q.erase(q.begin());
    std::vector<std::pair<int, ComponentType>> hits;
    for (int i = 0; i < (int)ComponentType::Count; ++i) {
        auto t = (ComponentType)i;
        std::string name = Low(ComponentTypeName(t));
        const Info* info = InfoFor(t);
        std::string alias = info ? Low(info->aliases) : "";
        int score = -1;
        if (q.empty()) score = 3;
        else if (name.rfind(q, 0) == 0) score = 0;
        else if (name.find(q) != std::string::npos) score = 1;
        else if (alias.find(q) != std::string::npos) score = 2;
        if (score >= 0) hits.push_back({score, t});
    }
    std::stable_sort(hits.begin(), hits.end(), [](auto& a, auto& b) { return a.first < b.first; });
    std::vector<ComponentType> out;
    for (auto& h : hits) out.push_back(h.second);
    return out;
}

const char* ComponentDescription(ComponentType t) {
    const Info* i = InfoFor(t);
    return i ? i->desc : "";
}

Json CopyComponent(const Component& c) {
    Json j;
    j["type"] = c.TypeName();
    j["data"] = c.ToJson();
    j["enabled"] = c.enabled;
    return j;
}

Component* PasteComponent(GameObject& o, const Json& clip) {
    if (!clip.is_object() || !clip.contains("type") || !clip["type"].is_string() || !clip.contains("data")) return nullptr;
    ComponentType t;
    if (!ComponentTypeFromName(clip["type"].get<std::string>(), t)) return nullptr;
    Component* c = o.Get(t);
    if (!c) c = o.Add(t);
    if (!c) return nullptr;
    c->FromJson(clip["data"]);
    c->enabled = clip.value("enabled", true);
    return c;
}

bool ResetComponent(GameObject& o, Component* c) {
    for (auto& p : o.components) {
        if (p.get() != c) continue;
        bool en = c->enabled;
        auto fresh = CreateComponent(c->Type());
        if (!fresh) return false;
        fresh->owner = &o;
        fresh->enabled = en;
        p = std::move(fresh);
        return true;
    }
    return false;
}

bool CanAddComponent(const GameObject& o, ComponentType t, std::string* why) {
    auto no = [&](const char* m) { if (why) *why = m; return false; };
    if (o.Get(t)) return no("Already has this component");
    if (o.isFolder) return no("Folders cannot hold components");
    if (t == ComponentType::CharacterController && o.Get(ComponentType::Rigidbody)) return no("Remove the Rigidbody first (CharacterController is kinematic)");
    if (t == ComponentType::Rigidbody && o.Get(ComponentType::CharacterController)) return no("CharacterController is kinematic; it cannot have a Rigidbody");
    return true;
}

std::vector<ComponentIssue> ValidateComponents(const GameObject& o) {
    std::vector<ComponentIssue> out;
    auto add = [&](ComponentType t, bool err, std::string m) { out.push_back({t, err, std::move(m)}); };
    bool collider = o.Get(ComponentType::BoxCollider) || o.Get(ComponentType::SphereCollider) || o.Get(ComponentType::MeshCollider);
    for (const auto& c : o.components) {
        switch (c->Type()) {
        case ComponentType::Rigidbody:
            if (!collider && !o.Get(ComponentType::CharacterController)) add(c->Type(), false, "No collider: it will fall through everything");
            if (o.Get(ComponentType::CharacterController)) add(c->Type(), true, "Conflicts with CharacterController");
            break;
        case ComponentType::Script:
            if (static_cast<const ScriptComponent*>(c.get())->scriptPath.empty()) add(c->Type(), true, "No script file assigned");
            break;
        case ComponentType::AudioSource:
            if (static_cast<const AudioSource*>(c.get())->clipPath.empty()) add(c->Type(), false, "No audio clip assigned");
            break;
        case ComponentType::MeshCollider:
            if (static_cast<const MeshCollider*>(c.get())->meshPath.empty()) add(c->Type(), true, "No mesh assigned");
            break;
        case ComponentType::MeshRenderer:
            if (static_cast<const MeshRenderer*>(c.get())->meshPath.empty()) add(c->Type(), true, "No mesh assigned");
            break;
        case ComponentType::Joint:
            if (!o.Get(ComponentType::Rigidbody)) add(c->Type(), true, "A Joint needs a Rigidbody on the same object");
            break;
        case ComponentType::Camera: {
            auto* cam = static_cast<const CameraComponent*>(c.get());
            if (cam->nearZ <= 0 || cam->nearZ >= cam->farZ) add(c->Type(), true, "Near plane must be above 0 and below Far");
            if (!cam->orthographic && (cam->fovDeg < 1 || cam->fovDeg > 179)) add(c->Type(), true, "Field of view must be between 1 and 179");
            break;
        }
        case ComponentType::CharacterController:
            if (!collider) add(c->Type(), false, "No collider: it only collides through its own capsule");
            break;
        default: break;
        }
    }
    return out;
}

const std::vector<ComponentPreset>& ComponentPresets() {
    static const std::vector<ComponentPreset> t = {
        {"static-prop", "Static Prop", "Mesh with a box collider"},
        {"physics-prop", "Physics Prop", "Mesh, box collider and dynamic Rigidbody"},
        {"player", "Player", "CharacterController with a camera"},
        {"point-light", "Point Light", "Warm point light"},
        {"sun", "Sun", "Directional light"},
        {"spot-light", "Spot Light", "Spotlight"},
        {"sound-emitter", "Sound Emitter", "Spatial looping AudioSource"},
        {"particles", "Particle Effect", "ParticleEmitter"},
    };
    return t;
}

int ApplyComponentPreset(GameObject& o, const std::string& id) {
    int n = 0;
    auto ensure = [&](ComponentType t) -> Component* {
        if (Component* c = o.Get(t)) return c;
        ++n;
        return o.Add(t);
    };
    if (id == "static-prop") { ensure(ComponentType::MeshRenderer); ensure(ComponentType::BoxCollider); }
    else if (id == "physics-prop") {
        ensure(ComponentType::MeshRenderer); ensure(ComponentType::BoxCollider);
        if (auto* rb = static_cast<Rigidbody*>(ensure(ComponentType::Rigidbody))) rb->isStatic = false;
    } else if (id == "player") { ensure(ComponentType::CharacterController); ensure(ComponentType::Camera); }
    else if (id == "point-light" || id == "sun" || id == "spot-light") {
        if (auto* l = static_cast<LightComponent*>(ensure(ComponentType::Light)))
            l->lightType = id == "sun" ? LightType::Directional : id == "spot-light" ? LightType::Spot : LightType::Point;
    } else if (id == "sound-emitter") {
        if (auto* a = static_cast<AudioSource*>(ensure(ComponentType::AudioSource))) { a->loop = true; a->spatial = true; }
    } else if (id == "particles") ensure(ComponentType::ParticleEmitter);
    return n;
}

} // namespace strata
