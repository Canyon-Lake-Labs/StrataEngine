// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// ImGui renderer for a UIRuntime draw list, plus input gathering. Shared by play mode,
// the player and the UI designer's live preview.
#pragma once

#include "UI/UITools.h"

struct ImDrawList;

namespace strata {

// Draws `draws` offset by (ox, oy), clipped to the w x h area.
void UIDrawToImGui(ImDrawList* dl, const std::vector<UIDraw>& draws, float ox, float oy, float w, float h);
// Mouse/keyboard from ImGui IO relative to (ox, oy). `active` false gives a pointer-less input.
UIInput UIGatherInput(float ox, float oy, bool active, bool allowKeys);
// Releases cached image textures (call when a document changes if memory matters).
void UIClearImageCache();

} // namespace strata
