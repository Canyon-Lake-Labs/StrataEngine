// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Pure-logic helpers behind the inspector (no ImGui): component search, copy/paste,
// reset, validation and presets.
#pragma once

#include "Components/Component.h"
#include "Scene/GameObject.h"
#include <string>
#include <vector>

namespace strata {

// --- Search: case-insensitive; matches the name or an alias ("light", "collider", "sound"...).
// Empty query returns every type. Results are ordered best match first (prefix before substring).
std::vector<ComponentType> SearchComponentTypes(const std::string& query);

// One-line description shown in the Add Component list.
const char* ComponentDescription(ComponentType t);

// --- Copy / paste: a component serialized as {"type": name, "data": {...}}.
Json CopyComponent(const Component& c);
// Pastes onto `o`. If the object already has that type its values are replaced (paste values);
// otherwise a new component is added. Returns the component or nullptr when the clip is invalid.
Component* PasteComponent(GameObject& o, const Json& clip);

// --- Reset: restores default property values, keeping the enabled flag. Returns false if not found.
bool ResetComponent(GameObject& o, Component* c);

// --- Validation
struct ComponentIssue { ComponentType type; bool error = false; std::string message; };
std::vector<ComponentIssue> ValidateComponents(const GameObject& o);
// Whether `t` may be added (reasons are written to `why` when not).
bool CanAddComponent(const GameObject& o, ComponentType t, std::string* why = nullptr);

// --- Presets: a named bundle of components with non-default values.
struct ComponentPreset { const char* id; const char* title; const char* description; };
const std::vector<ComponentPreset>& ComponentPresets();
// Adds the preset's components to `o` (skipping types it already has). Returns how many were added.
int ApplyComponentPreset(GameObject& o, const std::string& id);

} // namespace strata
