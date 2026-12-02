// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Persistent editor preferences, stored as key=value lines in UserData/editor.cfg.
#pragma once
#include <string>

namespace strata {

// Unknown keys are ignored and missing or out-of-range values keep their defaults,
// so older files (which only held arrowLookSpeed) still load.
struct EditorPrefs {
    int theme = 0;                              // ThemeKind as an int: 0 Dark, 1 Light, 2 Industrial
    float accent[3] = {0.95f, 0.55f, 0.15f};
    bool hideTooltips = false;
    bool showFps = false;
    bool snapEnabled = false;
    float snapStep = 0.5f;
    float angleStep = 15.0f;
    float arrowLookSpeed = 1.0f;
    float uiScale = 1.0f;
    std::string workspace = "General";   // active workspace preset or custom name
    bool showHierarchy = true, showInspector = true, showBrowser = true, showViewportTools = true;
};

EditorPrefs ParseEditorPrefs(const std::string& text);
std::string SerializeEditorPrefs(const EditorPrefs& p);

} // namespace strata
