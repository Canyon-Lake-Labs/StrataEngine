// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Edit > Preferences and Help > Keyboard Shortcuts windows.
#include "Editor/EditorApp.h"
#include "Editor/EditorShortcuts.h"
#include <imgui.h>

namespace strata {

void EditorApp::DrawPreferences() {
    if (!showPreferences) return;
    ImGui::SetNextWindowSize({440, 420}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Preferences", &showPreferences)) { ImGui::End(); return; }

    bool themeChanged = false;
    ImGui::SeparatorText("Appearance");
    const char* names[] = {"Dark", "Light", "Industrial"};
    int t = (int)theme;
    if (ImGui::Combo("Theme", &t, names, 3)) { theme = (ThemeKind)t; themeChanged = true; }
    if (ImGui::ColorEdit3("Accent colour", accent, ImGuiColorEditFlags_NoInputs)) themeChanged = true;
    if (ImGui::SliderFloat("UI scale", &uiScale, 0.5f, 3.0f, "%.2fx", ImGuiSliderFlags_AlwaysClamp)) themeChanged = true;
    if (ImGui::Button("Reset UI scale")) { uiScale = 1.0f; themeChanged = true; }
    if (themeChanged) ApplyTheme();
    ImGui::Checkbox("Show FPS counter", &showFps);
    if (ImGui::Checkbox("Hide tooltips and viewport hints", &hideTooltips) && hideTooltips) showViewportHelp = false;

    ImGui::SeparatorText("Snapping");
    ImGui::Checkbox("Snap to grid", &snapEnabled);
    ImGui::DragFloat("Move step", &snapStep, 0.05f, 0.01f, 100.0f, "%.2f");
    ImGui::DragFloat("Rotate step (deg)", &angleStep, 0.5f, 1.0f, 180.0f, "%.1f");
    if (snapStep < 0.01f) snapStep = 0.01f;
    if (angleStep < 1.0f) angleStep = 1.0f;

    ImGui::SeparatorText("Camera");
    ImGui::SliderFloat("Arrow-key look speed", &arrowLookSpeed, 0.1f, 5.0f, "%.2fx");

    ImGui::SeparatorText("Layout");
    ImGui::TextDisabled("Workspace: %s", activeWorkspace.c_str());
    if (ImGui::Button("Reset Layout")) ApplyWorkspace(activeWorkspace);
    ImGui::SameLine();
    if (ImGui::Button("Reset all preferences")) {
        theme = ThemeKind::Dark;
        accent[0] = 0.95f; accent[1] = 0.55f; accent[2] = 0.15f;
        uiScale = 1.0f; snapEnabled = false; snapStep = 0.5f; angleStep = 15.0f;
        arrowLookSpeed = 1.0f; hideTooltips = false; showFps = false;
        ApplyTheme();
    }
    ImGui::End();
}

void EditorApp::DrawShortcuts() {
    if (!showShortcuts) return;
    ImGui::SetNextWindowSize({460, 480}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Keyboard Shortcuts", &showShortcuts)) { ImGui::End(); return; }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##scfilter", "Search shortcuts...", &shortcutFilterBuf[0], sizeof(shortcutFilterBuf));
    std::string filter = shortcutFilterBuf;
    if (ImGui::BeginTable("##shortcuts", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Area", ImGuiTableColumnFlags_WidthFixed, 80);
        ImGui::TableSetupColumn("Keys", ImGuiTableColumnFlags_WidthFixed, 170);
        ImGui::TableSetupColumn("Action");
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        int shown = 0;
        for (const auto& s : EditorShortcuts()) {
            if (!ShortcutMatches(s, filter)) continue;
            ++shown;
            ImGui::TableNextRow();
            ImGui::TableNextColumn(); ImGui::TextDisabled("%s", s.category);
            ImGui::TableNextColumn(); ImGui::TextUnformatted(s.keys);
            ImGui::TableNextColumn(); ImGui::TextUnformatted(s.action);
        }
        if (!shown) { ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextDisabled("No match"); }
        ImGui::EndTable();
    }
    ImGui::End();
}

} // namespace strata
