// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Json.h"
#include "Renderer/Material.h"
#include <memory>
#include <string>

namespace strata {

class GameObject;
class Mesh;

enum class ComponentType {
    MeshRenderer, Camera, Light, Rigidbody, BoxCollider, SphereCollider, AudioSource, Script
};

class Component {
public:
    virtual ~Component() = default;
    virtual ComponentType Type() const = 0;
    virtual const char* TypeName() const = 0;
    virtual Json ToJson() const = 0;
    virtual void FromJson(const Json& j) = 0;
    virtual std::unique_ptr<Component> Clone() const = 0;

    GameObject* owner = nullptr;
    bool enabled = true;
};

const char* ComponentTypeName(ComponentType t);
bool ComponentTypeFromName(const std::string& name, ComponentType& out);
std::unique_ptr<Component> CreateComponent(ComponentType t);

// ---------------------------------------------------------------------------
class MeshRenderer : public Component {
public:
    ComponentType Type() const override { return ComponentType::MeshRenderer; }
    const char* TypeName() const override { return "MeshRenderer"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    std::string meshPath = "builtin:cube";   // builtin:cube|sphere|cylinder|plane or .obj path
    Material material;
    bool castShadows = true;
    bool receiveShadows = true;
};

class CameraComponent : public Component {
public:
    ComponentType Type() const override { return ComponentType::Camera; }
    const char* TypeName() const override { return "Camera"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    float fovDeg = 60.0f, nearZ = 0.1f, farZ = 500.0f, orthoSize = 5.0f;
    bool orthographic = false;
    bool primary = true;
};

enum class LightType { Directional = 0, Point = 1, Spot = 2 };

class LightComponent : public Component {
public:
    ComponentType Type() const override { return ComponentType::Light; }
    const char* TypeName() const override { return "Light"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    LightType lightType = LightType::Point;
    Vec3 color = {1, 1, 1};
    float intensity = 1.0f;
    float range = 12.0f;
    float spotAngleDeg = 40.0f;
    bool castShadows = false;
};

class Rigidbody : public Component {
public:
    ComponentType Type() const override { return ComponentType::Rigidbody; }
    const char* TypeName() const override { return "Rigidbody"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    float mass = 1.0f;
    bool isStatic = false;      // immovable, participates in collisions
    bool useGravity = true;
    float drag = 0.05f;
    float restitution = 0.3f;
    float friction = 0.4f;
    uint32_t collisionMask = 0xFFFFFFFFu;   // layers this body collides with

    // Runtime state (not serialized).
    Vec3 velocity;
};

class BoxCollider : public Component {
public:
    ComponentType Type() const override { return ComponentType::BoxCollider; }
    const char* TypeName() const override { return "BoxCollider"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    Vec3 center;
    Vec3 size = {1, 1, 1};   // local size, multiplied by world scale
    bool isTrigger = false;
};

class SphereCollider : public Component {
public:
    ComponentType Type() const override { return ComponentType::SphereCollider; }
    const char* TypeName() const override { return "SphereCollider"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    Vec3 center;
    float radius = 0.5f;     // local radius, multiplied by max world scale axis
    bool isTrigger = false;
};

class AudioSource : public Component {
public:
    ComponentType Type() const override { return ComponentType::AudioSource; }
    const char* TypeName() const override { return "AudioSource"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    std::string clipPath;
    float volume = 1.0f;
    float pitch = 1.0f;
    bool loop = false;
    bool playOnAwake = true;
    bool spatial = true;
    float minDistance = 1.0f, maxDistance = 25.0f;

    unsigned int runtimeSource = 0;   // OpenAL source handle while playing
};

class ScriptComponent : public Component {
public:
    ComponentType Type() const override { return ComponentType::Script; }
    const char* TypeName() const override { return "Script"; }
    Json ToJson() const override;
    void FromJson(const Json& j) override;
    std::unique_ptr<Component> Clone() const override;

    std::string scriptPath;   // project-relative .lua path
    int runtimeEnvRef = -1;   // Lua registry ref (runtime only)
    bool failed = false;
    std::string lastError;
};

} // namespace strata
