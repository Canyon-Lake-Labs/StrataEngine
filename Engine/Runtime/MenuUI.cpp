// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Runtime/MenuUI.h"
#include "Components/Component.h"
#include "Runtime/Runtime.h"
#include <imgui.h>

namespace strata {

void DrawGameMenu(Runtime& runtime, Scene& scene, MenuAction& action) {
    if (!runtime.MenuOpen()) return;
    MenuComponent* menu = runtime.Menu();
    if (!menu) { runtime.SetMenuOpen(false); return; }

    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImVec2 center(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.5f);
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(560, 0), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.96f);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_AlwaysAutoResize;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.055f, 0.06f, 0.075f, 0.97f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.18f, 0.23f, 1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.74f, 0.34f, 0.12f, 1));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.92f, 0.46f, 0.14f, 1));
    ImGui::Begin("##StrataGameMenu", nullptr, flags);

    const char* title = menu->title.empty() ? "STRATA ENGINE" : menu->title.c_str();
    ImGui::SetWindowFontScale(1.55f);
    ImGui::TextColored(ImVec4(0.95f, 0.55f, 0.18f, 1), "%s", title);
    ImGui::SetWindowFontScale(1.0f);
    if (!menu->subtitle.empty())
        ImGui::TextDisabled("%s", menu->subtitle.c_str());
    ImGui::Separator();
    ImGui::Spacing();

    auto activate = [&](const MenuButton& b) {
        if (b.action == "resume") runtime.SetMenuOpen(false);
        else if (b.action == "quit") action.quit = true;
        else if (b.action == "restart") { action.restart = true; runtime.SetMenuOpen(false); }
        else if (b.action == "load_scene") { action.scene = b.argument; runtime.SetMenuOpen(false); }
        else if (b.action == "run_script") {
            action.script = b.argument.empty() ? menu->customScriptPath : b.argument;
            runtime.SetMenuOpen(false);
        }
        else runtime.SetMenuOpen(false);
    };

    bool drewCustom = false;
    if (!menu->useDefault) {
        for (const auto& b : menu->buttons) {
            if (ImGui::Button(b.label.c_str(), ImVec2(-1, 34))) activate(b);
            drewCustom = true;
        }
    }
    if (!drewCustom) {
        if (ImGui::Button("New Game", ImVec2(-1, 34))) { action.restart = true; runtime.SetMenuOpen(false); }
        if (ImGui::Button("Resume", ImVec2(-1, 34))) runtime.SetMenuOpen(false);
        if (ImGui::Button("Quit", ImVec2(-1, 30))) action.quit = true;
    }

    if (!menu->chapters.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.95f, 0.55f, 0.18f, 1), "CHAPTERS");
        for (const auto& b : menu->chapters) {
            if (ImGui::Button(b.label.c_str(), ImVec2(-1, 28))) activate(b);
        }
    }

    if (!menu->customScriptPath.empty()) {
        ImGui::Spacing();
        ImGui::TextDisabled("Menu script: %s", menu->customScriptPath.c_str());
    }
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextDisabled("STRATA ENGINE  |  Canyon Lake Labs  |  Esc to resume");
    ImGui::End();
    ImGui::PopStyleColor(4);
    (void)scene;
}

} // namespace strata
