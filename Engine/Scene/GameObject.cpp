// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Scene/GameObject.h"
#include <algorithm>

namespace strata {

Mat4 Transform::WorldMatrix() const {
    Mat4 local = LocalMatrix();
    return parent ? parent->transform.WorldMatrix() * local : local;
}

Quat Transform::WorldRotation() const {
    Quat q = LocalRotation();
    return parent ? (parent->transform.WorldRotation() * q).Normalized() : q;
}

Vec3 Transform::WorldScale() const {
    return parent ? parent->transform.WorldScale() * scale : scale;
}

void Transform::SetWorldPosition(const Vec3& p) {
    position = parent ? parent->transform.WorldMatrix().Inverse().TransformPoint(p) : p;
}

void Transform::SetWorldRotation(const Quat& q) {
    Quat local = parent ? (parent->transform.WorldRotation().Conjugate() * q).Normalized() : q;
    euler = local.ToEulerDegrees();
}

Component* GameObject::Add(ComponentType t) {
    auto c = CreateComponent(t);
    if (!c) return nullptr;
    c->owner = this;
    components.push_back(std::move(c));
    return components.back().get();
}

Component* GameObject::Get(ComponentType t) const {
    for (auto& c : components) if (c->Type() == t) return c.get();
    return nullptr;
}

bool GameObject::Remove(Component* c) {
    auto it = std::find_if(components.begin(), components.end(), [&](auto& p) { return p.get() == c; });
    if (it == components.end()) return false;
    components.erase(it);
    return true;
}

bool GameObject::ActiveInHierarchy() const {
    for (const GameObject* o = this; o; o = o->transform.parent) if (!o->active) return false;
    return true;
}

bool GameObject::VisibleInHierarchy() const {
    for (const GameObject* o = this; o; o = o->transform.parent) if (!o->visible) return false;
    return true;
}

bool GameObject::IsDescendantOf(const GameObject* a) const {
    for (const GameObject* o = transform.parent; o; o = o->transform.parent) if (o == a) return true;
    return false;
}

} // namespace strata
