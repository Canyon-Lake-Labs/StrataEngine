// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/EditorActions.h"
#include <cctype>

namespace strata {

static std::string Lower(std::string v) {
    for (auto& ch : v) ch = (char)std::tolower((unsigned char)ch);
    return v;
}

const std::vector<EditorAction>& EditorActions() {
    static const std::vector<EditorAction> table = {
        {"file.new_scene",     "New Scene",                  "File",   ""},
        {"file.save",          "Save Scene",                 "File",   "Ctrl+S"},
        {"edit.undo",          "Undo",                       "Edit",   "Ctrl+Z"},
        {"edit.redo",          "Redo",                       "Edit",   "Ctrl+Shift+Z"},
        {"edit.duplicate",     "Duplicate Selection",        "Edit",   ""},
        {"edit.delete",        "Delete Selection",           "Edit",   "Delete"},
        {"edit.focus",         "Focus Selection",            "Edit",   "F"},
        {"play.play",          "Play",                       "Play",   "Ctrl+P"},
        {"play.pause",         "Pause",                      "Play",   ""},
        {"play.stop",          "Stop",                       "Play",   ""},
        {"build.export",       "Export Standalone Build",    "Build",  ""},
        {"build.compile",      "Compile Game",               "Build",  ""},
        {"build.run",          "Build and Run",              "Build",  ""},
        {"window.hierarchy",   "Toggle Hierarchy Panel",     "Window", ""},
        {"window.inspector",   "Toggle Inspector Panel",     "Window", ""},
        {"window.browser",     "Toggle Project Browser",     "Window", ""},
        {"window.assets",      "Toggle Asset Browser",       "Window", ""},
        {"window.console",     "Toggle Console",             "Window", "~"},
        {"window.output",      "Toggle Output Panel",        "Window", ""},
        {"window.profiler",    "Toggle Profiler Panel",      "Window", ""},
        {"window.sceneinspector", "Toggle Scene Inspector",    "Window", ""},
        {"window.buildlog",    "Toggle Build Log Panel",     "Window", ""},
        {"window.notifications","Toggle Notifications",      "Window", ""},
        {"window.preferences", "Open Preferences",           "Window", ""},
        {"window.shortcuts",   "Open Keyboard Shortcuts",    "Window", ""},
        {"window.reset_layout","Reset Layout",               "Window", ""},
    };
    return table;
}

const EditorAction* FindEditorAction(const std::string& id) {
    for (const auto& a : EditorActions())
        if (id == a.id) return &a;
    return nullptr;
}

bool ActionMatches(const EditorAction& a, const std::string& query) {
    if (query.empty()) return true;
    std::string q = Lower(query);
    return Lower(a.title).find(q) != std::string::npos || Lower(a.category).find(q) != std::string::npos ||
           Lower(a.id).find(q) != std::string::npos;
}

} // namespace strata
