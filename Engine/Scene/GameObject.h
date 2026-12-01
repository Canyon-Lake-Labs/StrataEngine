// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"
#include "Core/UUID.h"
#include "Components/Component.h"
#include <memory>
#include <string>
#include <vector>

namespace strata {

class Scene;
class GameObject;

// Local TRS with parent/child hierarchy. Rotation is stored as Euler degrees
// (Y*X*Z, see Quat::FromEuler) so the inspector round-trips exactly.
struct Transform {
    Vec3 position;
    Vec3 euler;
    Vec3 scale = {1, 1, 1};

    GameObject* owner = nullptr;
    GameObject* parent = nullptr;
    std::vector<GameObject*> children;

    Quat LocalRotation() const { return Quat::FromEuler(euler); }
    Mat4 LocalMatrix() const { return Mat4::TRS(position, LocalRotation(), scale); }
    Mat4 WorldMatrix() const;
    Vec3 WorldPosition() const { return WorldMatrix().TransformPoint({0, 0, 0}); }
    Quat WorldRotation() const;
    Vec3 WorldScale() const;

    void SetWorldPosition(const Vec3& p);
    void SetWorldRotation(const Quat& q);
    Vec3 Forward() const { return WorldRotation().Forward(); }
};

class GameObject {
public:
    explicit GameObject(UUID id, std::string n) : id(id), name(std::move(n)) { transform.owner = this; }

    UUID id;
    std::string name;
    bool active = true;     // inactive objects (and children) do not simulate or render
    bool visible = true;    // editor visibility toggle (render only)
    bool isFolder = false;  // hierarchy grouping node; carries no renderer/collider
    int layer = 0;          // 0..31
    std::vector<std::string> visgroups;   // Hammer-style editor organization tags
    Transform transform;
    Scene* scene = nullptr;

    template <typename T> T* Get() const {
        for (auto& c : components) if (auto* p = dynamic_cast<T*>(c.get())) return p;
        return nullptr;
    }
    template <typename T> T* Add() {
        auto c = std::make_unique<T>();
        T* raw = c.get();
        raw->owner = this;
        components.push_back(std::move(c));
        return raw;
    }
    Component* Add(ComponentType t);
    Component* Get(ComponentType t) const;
    bool Remove(Component* c);

    bool ActiveInHierarchy() const;
    bool VisibleInHierarchy() const;
    bool IsDescendantOf(const GameObject* o) const;

    std::vector<std::unique_ptr<Component>> components;
    bool pendingDestroy = false;
};

} // namespace strata
