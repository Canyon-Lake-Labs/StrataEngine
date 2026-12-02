// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/EditorShortcuts.h"
#include <algorithm>
#include <cctype>

namespace strata {

const std::vector<ShortcutInfo>& EditorShortcuts() {
    static const std::vector<ShortcutInfo> t = {
        {"File",     "Ctrl+N",         "New scene"},
        {"File",     "Ctrl+S",         "Save scene"},
        {"Edit",     "Ctrl+Z",         "Undo"},
        {"Edit",     "Ctrl+Y",         "Redo (also Ctrl+Shift+Z)"},
        {"Edit",     "Ctrl+D",         "Duplicate selection"},
        {"Edit",     "Ctrl+C",         "Copy selection"},
        {"Edit",     "Ctrl+V",         "Paste"},
        {"Edit",     "Delete",         "Delete selection"},
        {"Edit",     "Ctrl+,",         "Open Preferences"},
        {"Tools",    "1",              "Move gizmo"},
        {"Tools",    "2",              "Rotate gizmo"},
        {"Tools",    "3",              "Scale gizmo"},
        {"Tools",    "Shift+S",        "Select tool"},
        {"Tools",    "B",              "Block tool"},
        {"Tools",    "Shift+E",        "Entity tool"},
        {"Viewport", "F",              "Focus selection"},
        {"Viewport", "Right mouse + W/A/S/D", "Fly camera"},
        {"Viewport", "Right mouse + Q/E",     "Fly down / up"},
        {"Viewport", "Arrow keys",     "Look around (speed in Preferences)"},
        {"Play",     "Ctrl+P",         "Play / Stop"},
        {"Play",     "Ctrl+Esc",       "Stop play mode"},
        {"Window",   "`",              "Toggle console"},
        {"Window",   "Ctrl+Shift+P",   "Command palette"},
    };
    return t;
}

static std::string Lower(const std::string& s) {
    std::string o = s;
    std::transform(o.begin(), o.end(), o.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return o;
}

bool ShortcutMatches(const ShortcutInfo& s, const std::string& filter) {
    if (filter.empty()) return true;
    std::string f = Lower(filter);
    return Lower(s.category).find(f) != std::string::npos || Lower(s.keys).find(f) != std::string::npos ||
           Lower(s.action).find(f) != std::string::npos;
}

} // namespace strata
