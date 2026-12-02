// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// UI state of the script editor: open tabs, find bar, autocomplete popup, diagnostics caches.
#pragma once

#include "Editor/ScriptTools.h"
#include "Scripting/ScriptSystem.h"
#include <set>
#include <string>
#include <vector>

namespace strata {

// A background tab. The active tab lives in EditorApp::scriptEditorPath/Text/Dirty and is
// swapped in and out of here when the user switches.
struct ScriptTabData {
    std::string path, text;
    bool dirty = false;
    std::set<int> breakpoints;   // 0-based lines
    int scrollLine = 0;
};

struct ScriptRun { int col = 0, len = 0; TokKind kind = TokKind::Ident; };

struct ScriptEditorState {
    std::vector<ScriptTabData> tabs;     // tabs[active] is stale while active; use SyncActive()
    int active = -1;
    std::set<int> breakpoints;           // of the active tab

    // Find / replace
    bool showFind = false, focusFind = false;
    std::string findText, replaceText;
    FindOptions findOpts;
    int findIndex = 0;
    int jumpOffset = -1;                 // caret target requested by find / go-to / diagnostics
    int jumpSelectLen = 0;

    // Autocomplete
    bool acOpen = false, acForce = false;
    int acSel = 0, acPrevCursor = 0, lastCursor = 0;
    CompletionResult acResult;
    int acInsertIndex = -1;              // item accepted this frame

    // Caches, rebuilt when the text changes
    std::string cachedText;
    bool cacheValid = false;
    std::vector<std::vector<ScriptRun>> lineRuns;
    std::vector<std::string> lines;
    std::vector<Diagnostic> diagnostics;
    std::vector<FoldRegion> folds;

    // Debugger
    bool hasHit = false;
    ScriptSystem::BreakHit hit;
    std::vector<std::string> watches;
    std::string newWatch;
    std::vector<int> refLines;           // last "find references" result
    std::string refName;
    bool showPanels = true;
};

} // namespace strata
