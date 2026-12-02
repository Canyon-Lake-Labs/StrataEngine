// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Workspace presets: which panels are visible and how the dock area is divided.
#pragma once
#include <string>
#include <vector>

namespace strata {

struct WorkspacePreset {
    const char* name;
    const char* description;
    float left;      // fraction of width for the Hierarchy column (0 = hidden)
    float right;     // fraction for the Inspector column (0 = hidden)
    float bottom;    // fraction of height for the Project Browser row (0 = hidden)
    bool console;    // open the Console
    bool stats;      // open the Stats panel
};

const std::vector<WorkspacePreset>& WorkspacePresets();
const WorkspacePreset* FindWorkspacePreset(const std::string& name);

// Custom workspace names become file names; returns "" when nothing usable is left.
std::string SanitizeWorkspaceName(const std::string& name);

} // namespace strata
