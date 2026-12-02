// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <string>
#include <vector>

namespace strata {

// A menu/toolbar action that can also be found and run from the command palette.
struct EditorAction {
    const char* id;         // stable identifier, dispatched by EditorApp::RunAction
    const char* title;      // what the palette shows, e.g. "Save Scene"
    const char* category;   // File, Edit, Play, Build, Window, ...
    const char* keys;       // shortcut text, "" when none
};

const std::vector<EditorAction>& EditorActions();
const EditorAction* FindEditorAction(const std::string& id);
// Case-insensitive substring match on title, category or id; empty query matches all.
bool ActionMatches(const EditorAction& a, const std::string& query);

} // namespace strata
