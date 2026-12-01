// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

struct ImGuiIO;
struct ImFont;

namespace strata {

// Loads Arial from the host system when available, otherwise falls back to
// ImGui's built-in font. Arial is not bundled; it is only used if installed.
// Arial Bold Italic is loaded the same way (system font only) and is the
// default UI font when present. Both fonts are added to the atlas up front so
// SetUiFontBoldItalic() can switch at runtime without rebuilding the atlas.
// Call after ImGui::CreateContext() and before the first frame.
void LoadUiFont();
bool UiFontIsArial();

// Bold-italic availability and runtime toggle. SetUiFontBoldItalic(true) is a
// no-op (returns to regular) when Arial Bold Italic is not installed.
bool UiFontHasBoldItalic();
bool UiFontBoldItalic();
void SetUiFontBoldItalic(bool enabled);

// A larger face for splash/menu titles. Falls back to the regular UI font.
ImFont* LargeUiFont();

} // namespace strata
