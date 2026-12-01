// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/UiFont.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include <imgui.h>
#include <cstdlib>
#include <string>
#include <vector>

namespace strata {
namespace {
bool gArial = false;
}

void LoadUiFont() {
    ImGuiIO& io = ImGui::GetIO();
    std::vector<std::string> candidates;
#if defined(_WIN32)
    const char* windir = std::getenv("WINDIR");
    if (windir) candidates.push_back(std::string(windir) + "\\Fonts\\arial.ttf");
    candidates.push_back("C:\\Windows\\Fonts\\arial.ttf");
    candidates.push_back("C:\\Windows\\Fonts\\Arial.ttf");
#elif defined(__APPLE__)
    candidates.push_back("/Library/Fonts/Arial.ttf");
    candidates.push_back("/System/Library/Fonts/Supplemental/Arial.ttf");
#else
    candidates.push_back("/usr/share/fonts/truetype/msttcorefonts/Arial.ttf");
    candidates.push_back("/usr/share/fonts/truetype/msttcorefonts/arial.ttf");
    candidates.push_back("/usr/share/fonts/truetype/microsoft/Arial.ttf");
    candidates.push_back("/usr/share/fonts/truetype/microsoft/arial.ttf");
    if (const char* home = std::getenv("HOME"))
        candidates.push_back(std::string(home) + "/.local/share/fonts/Arial.ttf");
#endif
    for (const auto& path : candidates) {
        if (!fs::IsFile(path)) continue;
        ImFont* font = io.Fonts->AddFontFromFileTTF(path.c_str(), 16.0f);
        if (font) {
            io.FontDefault = font;
            gArial = true;
            STRATA_INFO("UI font: Arial ({})", path);
            return;
        }
    }
    io.FontDefault = io.Fonts->AddFontDefault();
    gArial = false;
    STRATA_INFO("UI font: built-in fallback (Arial not installed)");
}

bool UiFontIsArial() { return gArial; }

} // namespace strata
