// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Internal helpers shared by the script editor translation units.
#pragma once

#include "Editor/EditorApp.h"

namespace strata::scriptui {

void SyncActive(EditorApp& app);                       // store the live buffer into tabs[active]
void Activate(EditorApp& app, int index);
void CloseTab(EditorApp& app, int index);
void Rebuild(EditorApp& app);                          // refresh token / fold / diagnostic caches if text changed
bool IsGd(const std::string& path);
void JumpToLine(EditorApp& app, int line);             // caret request, applied by the text widget callback
void DrawFindBar(EditorApp& app);
void DrawProblems(EditorApp& app);
void DrawDebugPanel(EditorApp& app);
void PushDebugState(EditorApp& app);                   // breakpoints + watches into the running ScriptSystem
bool HitIsActive(EditorApp& app);                    // last break hit belongs to the active tab
void PollBreakHit(EditorApp& app);                     // call once per frame; pauses on a hit

} // namespace strata::scriptui
