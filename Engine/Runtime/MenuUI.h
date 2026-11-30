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

} // namespace strata
