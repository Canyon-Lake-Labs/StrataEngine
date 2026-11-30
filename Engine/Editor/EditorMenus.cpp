// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Main menu bar, toolbar and keyboard shortcuts.
#include "Editor/EditorApp.h"
#include "Core/Log.h"
#include <imgui.h>

namespace strata {

void EditorApp::HandleShortcuts() {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) return;
    bool ctrl = io.KeyCtrl, shift = io.KeyShift;
    bool editing = play == PlayState::Edit;
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) SaveScene();
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_N, false) && inProject) NewScene();
    if (ctrl && !shift && ImGui::IsKeyPressed(ImGuiKey_Z)) Undo();
    if ((ctrl && ImGui::IsKeyPressed(ImGuiKey_Y)) || (ctrl && shift && ImGui::IsKeyPressed(ImGuiKey_Z))) Redo();
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_D, false) && editing) DuplicateSelection();
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_P, false)) { if (editing) Play(); else Stop(); }
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) && editing && !ImGui::IsAnyItemActive()) DeleteSelection();
    if (!ctrl && !io.MouseDown[1]) {
        if (ImGui::IsKeyPressed(ImGuiKey_W, false)) tool = GizmoTool::Move;
        if (ImGui::IsKeyPressed(ImGuiKey_E, false)) tool = GizmoTool::Rotate;
        if (ImGui::IsKeyPressed(ImGuiKey_R, false)) tool = GizmoTool::Scale;
        if (ImGui::IsKeyPressed(ImGuiKey_F, false)) {
            if (auto* o = scene.PrimarySelection()) orbit.target = o->transform.WorldPosition();
        }
    }
    if (ImGui::IsKeyPressed(ImGuiKey_GraveAccent, false)) {
        console.open = !console.open;
        console.focusInput = console.open;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && play != PlayState::Edit && ctrl) Stop();
}

void EditorApp::DrawMenuBar() {
    if (!ImGui::BeginMainMenuBar()) return;
    bool editing = play == PlayState::Edit;

    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New Scene", "Ctrl+N", false, inProject && editing)) NewScene();
        if (ImGui::MenuItem("Save Scene", "Ctrl+S", false, inProject && editing)) SaveScene();
        if (ImGui::MenuItem("Close Project", nullptr, false, inProject)) CloseProject();
        ImGui::Separator();
        if (ImGui::MenuItem("Exit")) quit = true;
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
        if (ImGui::MenuItem("Undo", "Ctrl+Z", false, editing && !undoStack.empty())) Undo();
        if (ImGui::MenuItem("Redo", "Ctrl+Y", false, editing && !redoStack.empty())) Redo();
        ImGui::Separator();
        if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, editing && scene.PrimarySelection())) DuplicateSelection();
        if (ImGui::MenuItem("Delete", "Del", false, editing && scene.PrimarySelection())) DeleteSelection();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Assets")) {
        if (ImGui::MenuItem("Import Asset...", nullptr, false, inProject)) {
            std::string f = NativeDialog(false, false, "Import asset");
            if (!f.empty()) {
                std::string rel = AssetManager::Get().Import(f, m_browserDir.size() > 7 ? m_browserDir.substr(7) : std::string());
                if (rel.empty()) STRATA_ERROR("Import failed: {}", f);
                else STRATA_INFO("Imported {} -> {}", f, rel);
            }
        }
        if (ImGui::MenuItem("Reload Scripts", nullptr, false, inProject)) ExecCommand("editor_reload");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("GameObject")) {
        bool e = inProject && editing;
        if (ImGui::MenuItem("Create Empty", nullptr, false, e)) CreateObject("empty");
        if (ImGui::BeginMenu("3D Object", e)) {
            if (ImGui::MenuItem("Cube")) CreateObject("cube");
            if (ImGui::MenuItem("Sphere")) CreateObject("sphere");
            if (ImGui::MenuItem("Cylinder")) CreateObject("cylinder");
            if (ImGui::MenuItem("Plane")) CreateObject("plane");
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Light", e)) {
            if (ImGui::MenuItem("Directional")) CreateObject("light_dir");
            if (ImGui::MenuItem("Point")) CreateObject("light_point");
            if (ImGui::MenuItem("Spot")) CreateObject("light_spot");
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Camera", nullptr, false, e)) CreateObject("camera");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Component")) {
        GameObject* sel = scene.PrimarySelection();
        for (int i = 0; i < 8; ++i) {
            auto t = (ComponentType)i;
            if (ImGui::MenuItem(ComponentTypeName(t), nullptr, false, sel && editing && !sel->Get(t))) {
                sel->Add(t);
                MarkEdited();
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Scene")) {
        ImGui::MenuItem("Physics Settings", nullptr, &showPhysicsSettings);
        ImGui::MenuItem("Shadows", nullptr, &rs.shadows);
        ImGui::MenuItem("Sky", nullptr, &rs.sky);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Window")) {
        ImGui::MenuItem("Hierarchy", nullptr, &showHierarchy);
        ImGui::MenuItem("Inspector", nullptr, &showInspector);
        ImGui::MenuItem("Project Browser", nullptr, &showBrowser);
        if (ImGui::MenuItem("Console", "`", console.open)) console.open = !console.open;
        ImGui::MenuItem("Stats", nullptr, &showStats);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Tools")) {
        if (ImGui::BeginMenu("Theme")) {
            bool ch = false;
            if (ImGui::MenuItem("Dark", nullptr, theme == ThemeKind::Dark)) { theme = ThemeKind::Dark; ch = true; }
            if (ImGui::MenuItem("Light", nullptr, theme == ThemeKind::Light)) { theme = ThemeKind::Light; ch = true; }
            if (ImGui::MenuItem("Industrial", nullptr, theme == ThemeKind::Industrial)) { theme = ThemeKind::Industrial; ch = true; }
            ImGui::Separator();
            if (ImGui::ColorEdit3("Accent", accent, ImGuiColorEditFlags_NoInputs)) ch = true;
            if (ch) ApplyTheme();
            ImGui::EndMenu();
        }
        ImGui::MenuItem("Show FPS", nullptr, &showFps);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Build")) {
        bool canBuild = inProject && play == PlayState::Edit;
        if (ImGui::MenuItem("Export Standalone...", nullptr, false, canBuild)) ExportStandaloneBuild(true);
        if (ImGui::MenuItem("Build & Run", nullptr, false, canBuild)) BuildAndRun();
        ImGui::Separator();
        ImGui::TextDisabled("Default folder: <project>/Build/<name>");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Debug")) {
        ImGui::MenuItem("Wireframe", nullptr, &rs.wireframe);
        ImGui::MenuItem("Debug Overlays", nullptr, &rs.overlays);
        ImGui::MenuItem("Selection Outline", nullptr, &rs.outline);
        bool vs = window.GetVSync();
        if (ImGui::MenuItem("VSync", nullptr, &vs)) window.SetVSync(vs);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Help")) {
        if (ImGui::MenuItem("About Strata Engine")) showAbout = true;
        ImGui::EndMenu();
    }
    ImGui::EndMainMenuBar();
}

void EditorApp::DrawToolbar() {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y));
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, 34));
    ImGuiWindowFlags f = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
                         ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 4));
    ImGui::Begin("##toolbar", nullptr, f);
    bool editing = play == PlayState::Edit;
    bool proj = inProject;

    ImGui::BeginDisabled(!proj || !editing);
    if (ImGui::Button("Save")) SaveScene();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!editing || undoStack.empty());
    if (ImGui::Button("Undo")) Undo();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!editing || redoStack.empty());
    if (ImGui::Button("Redo")) Redo();
    ImGui::EndDisabled();
    ImGui::SameLine(); ImGui::TextDisabled("|"); ImGui::SameLine();

    ImGui::BeginDisabled(!proj);
    if (ImGui::Button(editing ? "Play" : "Stop")) { if (editing) Play(); else Stop(); }
    ImGui::SameLine();
    ImGui::BeginDisabled(editing);
    if (ImGui::Button(play == PlayState::Paused ? "Resume" : "Pause")) Pause();
    ImGui::SameLine();
    if (ImGui::Button("Step")) StepOnce();
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::SameLine(); ImGui::TextDisabled("|"); ImGui::SameLine();

    auto toolBtn = [&](const char* label, GizmoTool t) {
        bool on = tool == t;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        if (ImGui::Button(label)) tool = t;
        if (on) ImGui::PopStyleColor();
        ImGui::SameLine();
    };
    toolBtn("Move", GizmoTool::Move);
    toolBtn("Rotate", GizmoTool::Rotate);
    toolBtn("Scale", GizmoTool::Scale);
    if (ImGui::Button(localSpace ? "Local" : "Global")) localSpace = !localSpace;
    ImGui::SameLine(); ImGui::TextDisabled("|"); ImGui::SameLine();

    ImGui::Checkbox("Grid", &rs.grid);
    ImGui::SameLine();
    ImGui::Checkbox("Snap", &snapEnabled);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(70);
    ImGui::DragFloat("##step", &snapStep, 0.05f, 0.05f, 10.0f, "%.2f m");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(70);
    ImGui::DragFloat("##angle", &angleStep, 0.5f, 1.0f, 90.0f, "%.0f deg");
    ImGui::SameLine(); ImGui::TextDisabled("|"); ImGui::SameLine();

    ImGui::SetNextItemWidth(110);
    const char* views[] = {"Perspective", "Top", "Front", "Right"};
    static int view = 0;
    if (ImGui::Combo("##view", &view, views, 4)) {
        camera.orthographic = view != 0;
        if (view == 1) { orbit.pitchDeg = 89.0f; orbit.yawDeg = 0; }
        if (view == 2) { orbit.pitchDeg = 0; orbit.yawDeg = 0; }
        if (view == 3) { orbit.pitchDeg = 0; orbit.yawDeg = 90; }
    }
    if (play != PlayState::Edit) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.2f, 1), play == PlayState::Paused ? "PAUSED" : "PLAYING");
    } else if (sceneModified) {
        ImGui::SameLine();
        ImGui::TextDisabled("* unsaved");
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

} // namespace strata
