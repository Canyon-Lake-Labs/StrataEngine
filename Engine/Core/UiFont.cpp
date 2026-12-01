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
bool gBoldItalicWanted = true;
ImFont* gRegular = nullptr;
ImFont* gBoldItalic = nullptr;
ImFont* gLarge = nullptr;

std::vector<std::string> RegularCandidates() {
    std::vector<std::string> c;
#if defined(_WIN32)
    const char* windir = std::getenv("WINDIR");
    if (windir) c.push_back(std::string(windir) + "\\Fonts\\arial.ttf");
    c.push_back("C:\\Windows\\Fonts\\arial.ttf");
    c.push_back("C:\\Windows\\Fonts\\Arial.ttf");
#elif defined(__APPLE__)
    c.push_back("/Library/Fonts/Arial.ttf");
    c.push_back("/System/Library/Fonts/Supplemental/Arial.ttf");
#else
    c.push_back("/usr/share/fonts/truetype/msttcorefonts/Arial.ttf");
    c.push_back("/usr/share/fonts/truetype/msttcorefonts/arial.ttf");
    c.push_back("/usr/share/fonts/truetype/microsoft/Arial.ttf");
    c.push_back("/usr/share/fonts/truetype/microsoft/arial.ttf");
    if (const char* home = std::getenv("HOME"))
        c.push_back(std::string(home) + "/.local/share/fonts/Arial.ttf");
#endif
    return c;
}

std::vector<std::string> BoldItalicCandidates() {
    std::vector<std::string> c;
#if defined(_WIN32)
    const char* windir = std::getenv("WINDIR");
    if (windir) c.push_back(std::string(windir) + "\\Fonts\\arialbi.ttf");
    c.push_back("C:\\Windows\\Fonts\\arialbi.ttf");
    c.push_back("C:\\Windows\\Fonts\\Arialbi.ttf");
#elif defined(__APPLE__)
    c.push_back("/Library/Fonts/Arial Bold Italic.ttf");
    c.push_back("/System/Library/Fonts/Supplemental/Arial Bold Italic.ttf");
#else
    c.push_back("/usr/share/fonts/truetype/msttcorefonts/Arial_Bold_Italic.ttf");
    c.push_back("/usr/share/fonts/truetype/msttcorefonts/arialbi.ttf");
    c.push_back("/usr/share/fonts/truetype/microsoft/Arial_Bold_Italic.ttf");
    c.push_back("/usr/share/fonts/truetype/microsoft/arialbi.ttf");
    if (const char* home = std::getenv("HOME")) {
        c.push_back(std::string(home) + "/.local/share/fonts/Arial_Bold_Italic.ttf");
        c.push_back(std::string(home) + "/.local/share/fonts/arialbi.ttf");
    }
#endif
    return c;
}

ImFont* TryLoad(const std::vector<std::string>& candidates, const char* label, float size = 16.0f) {
    ImGuiIO& io = ImGui::GetIO();
    for (const auto& path : candidates) {
        if (!fs::IsFile(path)) continue;
        if (ImFont* font = io.Fonts->AddFontFromFileTTF(path.c_str(), size)) {
            STRATA_INFO("UI font: {} ({})", label, path);
            return font;
        }
    }
    return nullptr;
}
} // namespace

void LoadUiFont() {
    ImGuiIO& io = ImGui::GetIO();
    gRegular = TryLoad(RegularCandidates(), "Arial");
    gArial = gRegular != nullptr;
    if (!gRegular) {
        gRegular = io.Fonts->AddFontDefault();
        STRATA_INFO("UI font: built-in fallback (Arial not installed)");
    }
    gBoldItalic = TryLoad(BoldItalicCandidates(), "Arial Bold Italic");
    if (!gBoldItalic) STRATA_INFO("UI font: Arial Bold Italic not installed; using regular");
    gLarge = TryLoad(RegularCandidates(), "Arial Large", 32.0f);
    if (!gLarge) gLarge = gRegular;
    SetUiFontBoldItalic(gBoldItalicWanted);
}

bool UiFontIsArial() { return gArial; }
bool UiFontHasBoldItalic() { return gBoldItalic != nullptr; }
bool UiFontBoldItalic() { return gBoldItalicWanted && gBoldItalic != nullptr; }
ImFont* LargeUiFont() { return gLarge; }

void SetUiFontBoldItalic(bool enabled) {
    gBoldItalicWanted = enabled;
    if (!gRegular) return;   // LoadUiFont() not run yet; remembered for later
    ImGui::GetIO().FontDefault = (enabled && gBoldItalic) ? gBoldItalic : gRegular;
}

} // namespace strata
