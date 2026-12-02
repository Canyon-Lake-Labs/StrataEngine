// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/EditorWorkspace.h"
#include <cctype>

namespace strata {

const std::vector<WorkspacePreset>& WorkspacePresets() {
    // Only panels that exist today are arranged; presets never reference a missing panel.
    static const std::vector<WorkspacePreset> presets = {
        {"General",      "Balanced layout for everyday editing",           0.20f, 0.26f, 0.28f, false, false},
        {"Level Design", "Big viewport, browser for placing assets",       0.16f, 0.22f, 0.34f, false, false},
        {"Scripting",    "Browser and console up front, narrow viewport",  0.18f, 0.24f, 0.38f, true,  false},
        {"Animation",    "Inspector-heavy with a wide viewport",           0.14f, 0.34f, 0.22f, false, false},
        {"Materials",    "Large inspector and asset browser",              0.14f, 0.36f, 0.32f, false, false},
        {"Lighting",     "Viewport and inspector, stats for cost",         0.14f, 0.30f, 0.00f, false, true},
        {"UI Design",    "Hierarchy and inspector around the viewport",    0.24f, 0.30f, 0.20f, false, false},
        {"Physics",      "Inspector, hierarchy and stats",                 0.20f, 0.30f, 0.00f, false, true},
        {"Debugging",    "Console and stats with a short viewport",        0.18f, 0.24f, 0.30f, true,  true},
        {"Multiplayer",  "Hierarchy, console and stats for networked play",0.22f, 0.24f, 0.26f, true,  true},
    };
    return presets;
}

const WorkspacePreset* FindWorkspacePreset(const std::string& name) {
    for (const auto& p : WorkspacePresets())
        if (name == p.name) return &p;
    return nullptr;
}

std::string SanitizeWorkspaceName(const std::string& name) {
    std::string out;
    for (char ch : name) {
        unsigned char c = (unsigned char)ch;
        if (std::isalnum(c) || c == ' ' || c == '-' || c == '_') out += (char)c;
    }
    size_t a = out.find_first_not_of(' ');
    if (a == std::string::npos) return "";
    size_t b = out.find_last_not_of(' ');
    out = out.substr(a, b - a + 1);
    if (out.size() > 48) out.resize(48);
    return out;
}

} // namespace strata
