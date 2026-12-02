// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Editor theming: dark / light / industrial presets with a user accent colour.
#include "Editor/EditorApp.h"
#include <imgui.h>

namespace strata {

namespace {
ImVec4 Mix(const ImVec4& a, const ImVec4& b, float t) {
    return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}
ImVec4 Alpha(ImVec4 c, float a) { c.w = a; return c; }
} // namespace

void EditorApp::ApplyTheme() {
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();
    s.WindowRounding = 3.0f;
    s.FrameRounding = 3.0f;
    s.GrabRounding = 3.0f;
    s.TabRounding = 3.0f;
    s.ScrollbarRounding = 4.0f;
    s.PopupRounding = 3.0f;
    s.WindowBorderSize = 1.0f;
    s.FrameBorderSize = 0.0f;
    s.WindowPadding = ImVec2(8, 8);
    s.FramePadding = ImVec2(6, 3);
    s.ItemSpacing = ImVec2(7, 4);
    s.IndentSpacing = 16.0f;

    ImVec4 bg, panel, frame, text, border;
    switch (theme) {
    case ThemeKind::Light:
        bg = {0.90f, 0.91f, 0.92f, 1}; panel = {0.95f, 0.95f, 0.96f, 1};
        frame = {0.84f, 0.85f, 0.87f, 1}; text = {0.10f, 0.11f, 0.13f, 1};
        border = {0.68f, 0.69f, 0.72f, 1};
        break;
    case ThemeKind::Industrial:
        bg = {0.16f, 0.15f, 0.13f, 1}; panel = {0.20f, 0.19f, 0.16f, 1};
        frame = {0.27f, 0.25f, 0.21f, 1}; text = {0.90f, 0.88f, 0.80f, 1};
        border = {0.36f, 0.33f, 0.27f, 1};
        break;
    default:
        bg = {0.10f, 0.105f, 0.12f, 1}; panel = {0.135f, 0.14f, 0.16f, 1};
        frame = {0.20f, 0.21f, 0.24f, 1}; text = {0.90f, 0.91f, 0.93f, 1};
        border = {0.27f, 0.28f, 0.32f, 1};
        break;
    }
    ImVec4 acc(accent[0], accent[1], accent[2], 1.0f);
    ImVec4 accHot = Mix(acc, ImVec4(1, 1, 1, 1), 0.2f);
    ImVec4 accDim = Mix(acc, bg, 0.45f);

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = text;
    c[ImGuiCol_TextDisabled] = Mix(text, bg, 0.55f);
    c[ImGuiCol_WindowBg] = panel;
    c[ImGuiCol_ChildBg] = Alpha(bg, 0.0f);
    c[ImGuiCol_PopupBg] = Mix(panel, bg, 0.3f);
    c[ImGuiCol_Border] = border;
    c[ImGuiCol_FrameBg] = frame;
    c[ImGuiCol_FrameBgHovered] = Mix(frame, acc, 0.25f);
    c[ImGuiCol_FrameBgActive] = Mix(frame, acc, 0.45f);
    c[ImGuiCol_TitleBg] = bg;
    c[ImGuiCol_TitleBgActive] = Mix(bg, acc, 0.2f);
    c[ImGuiCol_TitleBgCollapsed] = bg;
    c[ImGuiCol_MenuBarBg] = bg;
    c[ImGuiCol_ScrollbarBg] = Alpha(bg, 0.6f);
    c[ImGuiCol_ScrollbarGrab] = frame;
    c[ImGuiCol_ScrollbarGrabHovered] = accDim;
    c[ImGuiCol_ScrollbarGrabActive] = acc;
    c[ImGuiCol_CheckMark] = acc;
    c[ImGuiCol_SliderGrab] = acc;
    c[ImGuiCol_SliderGrabActive] = accHot;
    c[ImGuiCol_Button] = frame;
    c[ImGuiCol_ButtonHovered] = accDim;
    c[ImGuiCol_ButtonActive] = acc;
    c[ImGuiCol_Header] = Mix(frame, acc, 0.3f);
    c[ImGuiCol_HeaderHovered] = Mix(frame, acc, 0.5f);
    c[ImGuiCol_HeaderActive] = acc;
    c[ImGuiCol_Separator] = border;
    c[ImGuiCol_SeparatorHovered] = acc;
    c[ImGuiCol_SeparatorActive] = accHot;
    c[ImGuiCol_ResizeGrip] = Alpha(acc, 0.25f);
    c[ImGuiCol_ResizeGripHovered] = Alpha(acc, 0.65f);
    c[ImGuiCol_ResizeGripActive] = acc;
    c[ImGuiCol_Tab] = bg;
    c[ImGuiCol_TabHovered] = accDim;
    c[ImGuiCol_TabSelected] = Mix(panel, acc, 0.25f);
    c[ImGuiCol_TabDimmed] = bg;
    c[ImGuiCol_TabDimmedSelected] = panel;
    c[ImGuiCol_DockingPreview] = Alpha(acc, 0.5f);
    c[ImGuiCol_DockingEmptyBg] = bg;
    c[ImGuiCol_TextSelectedBg] = Alpha(acc, 0.35f);
    c[ImGuiCol_DragDropTarget] = accHot;
    c[ImGuiCol_NavCursor] = acc;
    c[ImGuiCol_TableHeaderBg] = bg;
    c[ImGuiCol_TableBorderStrong] = border;
    c[ImGuiCol_TableBorderLight] = Alpha(border, 0.5f);
    c[ImGuiCol_TableRowBgAlt] = Alpha(frame, 0.2f);
    s.FontScaleMain = uiScale;
}

} // namespace strata
