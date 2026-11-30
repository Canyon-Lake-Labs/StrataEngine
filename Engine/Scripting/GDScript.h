// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>

namespace strata {

// Translates the useful, game-facing subset of GDScript into the engine's Lua
// environment. It is intentionally a small source translator, not a second
// virtual machine: callbacks, variables, if/for/while blocks and common Godot
// calls are supported, and unsupported constructs produce a clear error.
std::string GDScriptToLua(const std::string& source, std::string* error = nullptr);

} // namespace strata
