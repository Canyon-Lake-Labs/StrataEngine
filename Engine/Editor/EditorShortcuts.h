// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Single table of editor keyboard shortcuts, shown in Help > Keyboard Shortcuts.
#pragma once
#include <string>
#include <vector>

namespace strata {

struct ShortcutInfo {
    const char* category;
    const char* keys;
    const char* action;
};

const std::vector<ShortcutInfo>& EditorShortcuts();
// Case-insensitive match against category, keys and action. Empty filter matches everything.
bool ShortcutMatches(const ShortcutInfo& s, const std::string& filter);

} // namespace strata
