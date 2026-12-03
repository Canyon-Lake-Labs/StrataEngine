// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Scene/object inspection as JSON, shared by the Inspector window and remote runtime inspection.
#pragma once

#include "Core/Json.h"
#include <string>
#include <vector>

namespace strata {

class Scene;
class GameObject;

// Hierarchy: [{id,name,active,components:[..],children:[..]}] plus scene totals.
Json SceneTreeJson(const Scene& scene);
// Full serialized object (same schema as .strscene) plus world transform; null when the id is unknown.
Json ObjectJson(const Scene& scene, const std::string& id);
// Component type names present on an object, from its serialized form.
std::vector<std::string> ComponentNames(const Scene& scene, const GameObject& obj);

// Snapshot of perf counters, timers and memory (the /stats payload).
Json StatsJson();

// Route table for the remote inspection server. `scene` may be null (editing with nothing loaded).
// Returns "" for unknown routes.
std::string DebugRoute(const std::string& path, const Scene* scene);

} // namespace strata
