// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

struct ImGuiIO;

namespace strata {

// Loads Arial from the host system when available, otherwise falls back to
// ImGui's built-in font. Arial is not bundled; it is only used if installed.
void LoadUiFont();
bool UiFontIsArial();

} // namespace strata
