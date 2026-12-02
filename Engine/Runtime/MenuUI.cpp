// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Runtime/MenuUI.h"
#include "Components/Component.h"
#include "Runtime/Runtime.h"
#include "Scripting/ScriptSystem.h"
#include "UI/UIDraw.h"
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

void DrawScriptHud(Runtime& runtime, float ox, float oy, float w, float h) {
    ScriptSystem& sc = runtime.Scripts();
    sc.SetHudViewport(w, h);
    // Game UI document first (under the immediate-mode HUD).
    UIRuntime& ui = sc.UI();
    if (!ui.Doc().root.children.empty()) {
        ImGuiIO& io = ImGui::GetIO();
        bool inside = io.MousePos.x >= ox && io.MousePos.y >= oy && io.MousePos.x < ox + w && io.MousePos.y < oy + h;
        ui.Update(io.DeltaTime, w, h, UIGatherInput(ox, oy, inside, ui.WantsTextInput()));
        UIDrawToImGui(ImGui::GetForegroundDrawList(), ui.Draws(), ox, oy, w, h);
    }
    const auto& cmds = sc.Hud();
    if (cmds.empty()) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->PushClipRect(ImVec2(ox, oy), ImVec2(ox + w, oy + h), true);
    auto col = [](const HudCmd& c, float aMul = 1.0f) {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(c.color[0], c.color[1], c.color[2], c.color[3] * aMul));
    };
    for (const HudCmd& c : cmds) {
        ImVec2 p(ox + c.x, oy + c.y);
        switch (c.kind) {
            case HudCmd::Kind::Text:
                dl->AddText(nullptr, c.size, ImVec2(p.x + 1, p.y + 1), IM_COL32(0, 0, 0, 160), c.text.c_str());
                dl->AddText(nullptr, c.size, p, col(c), c.text.c_str());
                break;
            case HudCmd::Kind::Rect:
                dl->AddRectFilled(p, ImVec2(p.x + c.w, p.y + c.h), col(c));
                break;
            case HudCmd::Kind::Bar:
                dl->AddRectFilled(p, ImVec2(p.x + c.w, p.y + c.h), IM_COL32(0, 0, 0, 150));
                dl->AddRectFilled(p, ImVec2(p.x + c.w * c.frac, p.y + c.h), col(c));
                dl->AddRect(p, ImVec2(p.x + c.w, p.y + c.h), IM_COL32(255, 255, 255, 120));
                break;
        }
    }
    dl->PopClipRect();
}

} // namespace strata
