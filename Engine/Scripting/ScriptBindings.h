// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

struct lua_State;

namespace strata {

class ScriptSystem;
class GameObject;

// Installs Input, Time, Scene, log/print and the GameObject userdata type.
void RegisterScriptApi(lua_State* L, ScriptSystem* sys);
// Pushes a GameObject handle (userdata holding the UUID).
void PushObject(lua_State* L, GameObject* obj);

} // namespace strata
