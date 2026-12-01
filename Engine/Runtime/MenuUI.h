// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>

namespace strata {

class Runtime;
class Scene;
struct MenuAction {
    bool quit = false;
    bool restart = false;
    std::string scene;
    std::string script;
};

// Draws the Scene's MenuComponent with Dear ImGui when Runtime::MenuOpen() is
// true. The editor Game View and the standalone player share this overlay.
void DrawGameMenu(Runtime& runtime, Scene& scene, MenuAction& action);

// Draws the Lua Hud.* queue into the rectangle (originX, originY, w, h) of the
// foreground draw list. Call once per frame while a game is running.
void DrawScriptHud(Runtime& runtime, float originX, float originY, float w, float h);

} // namespace strata
