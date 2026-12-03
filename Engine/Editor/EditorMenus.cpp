// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Main menu bar, toolbar and keyboard shortcuts.
#include "Renderer/RenderMath.h"
#include "Core/UiFont.h"
#include "Editor/EditorApp.h"
#include <algorithm>
#include "Core/Log.h"
#include <imgui.h>
#include <imgui_internal.h>

namespace strata {

void EditorApp::HandleShortcuts() {
    ImGuiIO& io = ImGui::GetIO();
    bool ctrl = io.KeyCtrl, shift = io.KeyShift;
    if (ctrl && shift && ImGui::IsKeyPressed(ImGuiKey_P, false)) { OpenCommandPalette(); return; }
    if (io.WantTextInput) return;
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Comma, false)) showPreferences = true;
    bool editing = play == PlayState::Edit;
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) SaveScene();
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_N, false) && inProject) NewScene();
    if (ctrl && !shift && ImGui::IsKeyPressed(ImGuiKey_Z)) Undo();
    if ((ctrl && ImGui::IsKeyPressed(ImGuiKey_Y)) || (ctrl && shift && ImGui::IsKeyPressed(ImGuiKey_Z))) Redo();
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_D, false) && editing) DuplicateSelection();
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_C, false) && editing) CopySelection();
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_V, false) && editing) PasteClipboard();
    if (ctrl && !shift && ImGui::IsKeyPressed(ImGuiKey_P, false)) { if (editing) Play(); else Stop(); }
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) && editing && !ImGui::IsAnyItemActive()) DeleteSelection();
    if (editing && !ctrl && !io.MouseDown[1]) {
        // Hammer-style tool keys. Move/Rotate/Scale deliberately avoid WASD.
        if (ImGui::IsKeyPressed(ImGuiKey_1, false)) tool = GizmoTool::Move;
        if (ImGui::IsKeyPressed(ImGuiKey_2, false)) tool = GizmoTool::Rotate;
        if (ImGui::IsKeyPressed(ImGuiKey_3, false)) tool = GizmoTool::Scale;
        if (shift && ImGui::IsKeyPressed(ImGuiKey_S, false)) editorTool = EditorTool::Select;
        if (ImGui::IsKeyPressed(ImGuiKey_B, false)) editorTool = EditorTool::Block;
        if (shift && ImGui::IsKeyPressed(ImGuiKey_E, false)) editorTool = EditorTool::Entity;
        if (ImGui::IsKeyPressed(ImGuiKey_F, false)) FocusSelection();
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
        if (ImGui::MenuItem("Import VMF...", nullptr, false, inProject && editing)) ImportVmf();
        if (ImGui::MenuItem("Import FGD...", nullptr, false, editing)) ImportFgd();
        if (ImGui::MenuItem("FGD Entity Classes", nullptr, &showFgd, editing)) {}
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
        if (ImGui::MenuItem("Copy", "Ctrl+C", false, editing && scene.PrimarySelection())) CopySelection();
        if (ImGui::MenuItem("Paste", "Ctrl+V", false, editing && hasClipboard)) PasteClipboard();
        if (ImGui::MenuItem("Delete", "Del", false, editing && scene.PrimarySelection())) DeleteSelection();
        ImGui::Separator();
        if (ImGui::MenuItem("Carve Selection", nullptr, false, editing && scene.Selection().size() >= 2)) CarveSelection();
        ImGui::Separator();
        if (ImGui::MenuItem("Preferences...", "Ctrl+,")) showPreferences = true;
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View")) {
        if (ImGui::BeginMenu("Theme")) {
            bool ch = false;
            if (ImGui::MenuItem("Dark", nullptr, theme == ThemeKind::Dark)) { theme = ThemeKind::Dark; ch = true; }
            if (ImGui::MenuItem("Light", nullptr, theme == ThemeKind::Light)) { theme = ThemeKind::Light; ch = true; }
            if (ImGui::MenuItem("Industrial", nullptr, theme == ThemeKind::Industrial)) { theme = ThemeKind::Industrial; ch = true; }
            if (ch) ApplyTheme();
            ImGui::EndMenu();
        }
        bool boldItalic = UiFontBoldItalic();
        ImGui::BeginDisabled(!UiFontHasBoldItalic());
        if (ImGui::MenuItem("Bold Italic UI Font", nullptr, boldItalic)) SetUiFontBoldItalic(!boldItalic);
        ImGui::EndDisabled();
        if (!hideTooltips && !UiFontHasBoldItalic() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Arial Bold Italic is not installed on this system.");
        if (ImGui::MenuItem("Hide Tooltips", nullptr, &hideTooltips) && hideTooltips)
            showViewportHelp = false;
        ImGui::MenuItem("Show FPS", nullptr, &showFps);
        ImGui::Separator();
        if (ImGui::BeginMenu("Quality")) {
            if (ImGui::MenuItem("Very Low")) ApplyRenderQuality(rs, RenderQuality::VeryLow);
            if (ImGui::MenuItem("Low")) ApplyRenderQuality(rs, RenderQuality::Low);
            if (ImGui::MenuItem("Medium")) ApplyRenderQuality(rs, RenderQuality::Medium);
            if (ImGui::MenuItem("High")) ApplyRenderQuality(rs, RenderQuality::High);
            if (ImGui::MenuItem("Ultra")) ApplyRenderQuality(rs, RenderQuality::Ultra);
            if (ImGui::MenuItem("Custom")) ApplyRenderQuality(rs, RenderQuality::Custom);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Render Settings")) {
            ImGui::MenuItem("Shadows", nullptr, &rs.shadows);
            ImGui::MenuItem("Sky", nullptr, &rs.sky);
            ImGui::MenuItem("Bloom", nullptr, &rs.bloom);
            ImGui::MenuItem("FXAA", nullptr, &rs.fxaa);
            ImGui::MenuItem("Sharpen", nullptr, &rs.sharpen);
            ImGui::MenuItem("Fog", nullptr, &rs.fog);
            ImGui::MenuItem("SSAO", nullptr, &rs.ssao);
            ImGui::BeginDisabled(!rs.ssao);
            ImGui::SetNextItemWidth(100);
            ImGui::DragFloat("SSAO Strength", &rs.ssaoStrength, 0.01f, 0.0f, 1.0f, "%.2f");
            ImGui::EndDisabled();
            ImGui::SetNextItemWidth(100);
            ImGui::DragFloat("Exposure", &rs.exposure, 0.01f, 0.1f, 4.0f, "%.2f");
            ImGui::SameLine(); ImGui::TextDisabled("(%+.1f EV)", EVFromExposure(rs.exposure));
            ImGui::SetNextItemWidth(140);
            if (ImGui::BeginCombo("Tone Mapping", ToneMapperName((ToneMapper)rs.toneMapper))) {
                for (int i = 0; i <= (int)ToneMapper::Linear; ++i)
                    if (ImGui::Selectable(ToneMapperName((ToneMapper)i), rs.toneMapper == i)) rs.toneMapper = i;
                ImGui::EndCombo();
            }
            ImGui::MenuItem("Frustum Culling", nullptr, &rs.frustumCulling);
            ImGui::SetNextItemWidth(100);
            ImGui::DragFloat("Bloom Strength", &rs.bloomStrength, 0.01f, 0.0f, 2.0f, "%.2f");
            ImGui::DragInt("Shadow Resolution", &rs.shadowResolution, 256, 256, 4096);
            ImGui::Checkbox("Soft Shadows", &rs.softShadows);
            ImGui::DragFloat("Shadow Bias", &rs.shadowBias, 0.00001f, 0.00005f, 0.01f, "%.5f");
            ImGui::DragFloat("Shadow Softness", &rs.shadowSoftness, 0.01f, 0.0f, 1.0f, "%.2f");
            ImGui::MenuItem("Grid", nullptr, &rs.grid);
            ImGui::MenuItem("Physics Debug", nullptr, &showPhysicsDebug);
            ImGui::MenuItem("Overlays", nullptr, &rs.overlays);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Visibility Groups")) {
            auto groups = scene.AllVisgroups();
            if (groups.empty()) ImGui::TextDisabled("No visgroups yet.");
            for (const auto& g : groups) {
                bool hidden = scene.HiddenVisgroups().count(g) != 0;
                if (ImGui::MenuItem(g.c_str(), nullptr, !hidden)) scene.SetVisgroupHidden(g, !hidden);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Show All")) {
                for (const auto& g : scene.AllVisgroups()) scene.SetVisgroupHidden(g, false);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Debug Views")) {
            ImGui::MenuItem("Wireframe", nullptr, &rs.wireframe);
            ImGui::MenuItem("Debug Overlays", nullptr, &rs.overlays);
            bool ccDebug = runtime.ControllerDebugAll();
            if (ImGui::MenuItem("Controller Debug (all)", nullptr, &ccDebug)) runtime.SetControllerDebugAll(ccDebug);
            ImGui::MenuItem("Selection Outline", nullptr, &rs.outline);
            bool vs = window.GetVSync();
            if (ImGui::MenuItem("VSync", nullptr, &vs)) window.SetVSync(vs);
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Command Palette...", "Ctrl+Shift+P")) OpenCommandPalette();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Project")) {
        bool canBuild = inProject && editing;
        if (ImGui::MenuItem("Import Asset...", nullptr, false, inProject)) {
            std::string f = NativeDialog(false, false, "Import asset");
            if (!f.empty()) {
                std::string rel = AssetManager::Get().Import(f, m_browserDir.size() > 7 ? m_browserDir.substr(7) : std::string());
                if (rel.empty()) STRATA_ERROR("Import failed: {}", f);
                else STRATA_INFO("Imported {} -> {}", f, rel);
            }
        }
        if (ImGui::MenuItem("Reload Scripts", nullptr, false, inProject)) ExecCommand("editor_reload");
        if (ImGui::MenuItem("New GDScript...", nullptr, false, inProject)) CreateScriptAsset(true);
        if (ImGui::MenuItem("New Lua Script...", nullptr, false, inProject)) CreateScriptAsset(false);
        ImGui::Separator();
        ImGui::MenuItem("Chapter Settings", nullptr, &showChapterSettings);
        ImGui::MenuItem("Physics Settings", nullptr, &showPhysicsSettings);
        if (ImGui::MenuItem("Project Settings...", nullptr, false, inProject)) showProjectSettings = true;
        ImGui::Separator();
        if (ImGui::MenuItem("Build & Run", nullptr, false, canBuild)) BuildAndRun();
        if (ImGui::MenuItem("Export Standalone...", nullptr, false, canBuild)) ExportStandaloneBuild(true);
        if (ImGui::MenuItem("Compile Game...", nullptr, false, canBuild)) CompileGameBuild(true);
        ImGui::TextDisabled("Default folder: <project>/Build/<name>");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("GameObject")) {
        bool e = inProject && editing;
        if (ImGui::MenuItem("Create Empty", nullptr, false, e)) CreateObject("empty");
        if (ImGui::MenuItem("New Folder", nullptr, false, e)) CreateObject("folder");
        if (ImGui::MenuItem("Create Prefab from Selection", nullptr, false, e && scene.PrimarySelection()))
            CreatePrefabFromSelection();
        if (ImGui::BeginMenu("3D Object", e)) {
            if (ImGui::MenuItem("Cube")) CreateObject("cube");
            if (ImGui::MenuItem("Sphere")) CreateObject("sphere");
            if (ImGui::MenuItem("Cylinder")) CreateObject("cylinder");
            if (ImGui::MenuItem("Plane")) CreateObject("plane");
            if (ImGui::MenuItem("Displacement / Terrain")) CreateObject("displacement");
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Light", e)) {
            if (ImGui::MenuItem("Directional")) CreateObject("light_dir");
            if (ImGui::MenuItem("Point")) CreateObject("light_point");
            if (ImGui::MenuItem("Spot")) CreateObject("light_spot");
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Camera", nullptr, false, e)) CreateObject("camera");
        if (ImGui::BeginMenu("Weapons / Tools", e)) {
            if (ImGui::MenuItem("Rifle")) CreateObject("weapon_rifle");
            if (ImGui::MenuItem("Physics Gun")) CreateObject("weapon_physgun");
            if (ImGui::MenuItem("Shotgun")) CreateObject("weapon_shotgun");
            ImGui::Separator();
            if (ImGui::MenuItem("Remove All Weapons From Scene")) RemoveAllWeapons();
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Game Menu", nullptr, false, e)) CreateObject("game_menu");
        if (ImGui::MenuItem("Entity I/O Trigger", nullptr, false, e)) CreateObject("entity_io");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Component")) {
        GameObject* sel = scene.PrimarySelection();
        for (int i = 0; i < (int)ComponentType::Count; ++i) {
            auto t = (ComponentType)i;
            if (ImGui::MenuItem(ComponentTypeName(t), nullptr, false, sel && editing && !sel->Get(t))) {
                sel->Add(t);
                MarkEdited();
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Window")) {
        if (ImGui::BeginMenu("Workspace")) { DrawWorkspaceMenu(); ImGui::EndMenu(); }
        ImGui::Separator();
        ImGui::MenuItem("Hierarchy", nullptr, &showHierarchy);
        ImGui::MenuItem("Inspector", nullptr, &showInspector);
        ImGui::MenuItem("Project Browser", nullptr, &showBrowser);
        ImGui::MenuItem("Asset Browser", nullptr, &showAssets);
        if (ImGui::MenuItem("Console", "`", console.open)) console.open = !console.open;
        ImGui::MenuItem("Output", nullptr, &showOutput);
        ImGui::MenuItem("Profiler", nullptr, &showProfiler);
        ImGui::MenuItem("Scene Inspector", nullptr, &showSceneInspector);
        ImGui::MenuItem("Build Log", nullptr, &showBuildLog);
        ImGui::MenuItem("Script Editor", nullptr, &showScriptEditor);
        ImGui::MenuItem("Material & Shader Editor", nullptr, &showMaterialEditor);
        ImGui::MenuItem("Animation", nullptr, &showAnimationEditor);
        ImGui::MenuItem("UI Designer", nullptr, &showUIDesigner);
        ImGui::MenuItem("Navigation", nullptr, &showNavigation);
        ImGui::MenuItem("Stats", nullptr, &showStats);
        {
            size_t unread = notes.UnreadCount();
            std::string label = unread ? "Notifications (" + std::to_string(unread) + ")" : "Notifications";
            ImGui::MenuItem(label.c_str(), nullptr, &showNotifications);
        }
        if (ImGui::MenuItem("Viewport Tools", nullptr, &showViewportTools) && showViewportTools)
            resetViewportToolsPos = true;
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Help")) {
        if (ImGui::MenuItem("Keyboard Shortcuts...")) showShortcuts = true;
        if (ImGui::MenuItem("Command Palette...", "Ctrl+Shift+P")) OpenCommandPalette();
        ImGui::Separator();
        if (ImGui::MenuItem("Check for Updates...")) showUpdater = true;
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
    ImGui::SameLine();
    ImGui::BeginDisabled(!proj || !editing);
    if (ImGui::Button("Build")) BuildAndRun();
    ImGui::EndDisabled();
    if (!hideTooltips && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Build & Run (Build menu has export options)");
    ImGui::SameLine(); ImGui::TextDisabled("|"); ImGui::SameLine();

    ImGui::SetNextItemWidth(110);
    const char* views[] = {"Perspective", "Top", "Front", "Right"};
    if (ImGui::Combo("##view", &viewMode, views, 4)) {
        camera.orthographic = viewMode != 0;
        fly.SetView(viewMode);
    }
    if (play != PlayState::Edit) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.2f, 1), play == PlayState::Paused ? "PAUSED" : "PLAYING");
    } else if (sceneModified) {
        ImGui::SameLine();
        ImGui::TextDisabled("* unsaved");
    }
    // Workspace selector, right-aligned
    ImGui::SameLine(std::max(ImGui::GetCursorPosX() + 8.0f, ImGui::GetWindowWidth() - 200.0f));
    ImGui::SetNextItemWidth(184);
    if (ImGui::BeginCombo("##workspace", activeWorkspace.c_str())) {
        DrawWorkspaceMenu();
        ImGui::EndCombo();
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

// Floating transform/tool palette parked at the top-left of the Viewport panel.
// Called after DrawViewport() so it can anchor to the viewport's screen rect.
void EditorApp::DrawViewportTools() {
    if (!showViewportTools || !viewportVisible || !viewportSceneMode) return;
    ImVec2 initialPos(viewportOrigin[0] + viewportSize[0] - 10, viewportOrigin[1] + 10);
    ImGui::SetNextWindowPos(initialPos, resetViewportToolsPos ? ImGuiCond_Always : ImGuiCond_FirstUseEver,
                            ImVec2(1.0f, 0.0f));
    resetViewportToolsPos = false;
    ImGui::SetNextWindowBgAlpha(0.78f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6, 4));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 3));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 5.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.07f, 0.07f, 0.09f, 0.78f));
    ImGuiWindowFlags f = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar |
                         ImGuiWindowFlags_NoCollapse;
    if (ImGui::Begin("Viewport Tools", &showViewportTools, f)) {
        // Keep this palette above the Viewport content; it is clamped inside the
        // viewport so it cannot cover unrelated editor panels.
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
        // Stay inside the Viewport rectangle; dragging is clamped to the viewport.
        ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        float minX = viewportOrigin[0], minY = viewportOrigin[1];
        float maxX = std::max(minX, viewportOrigin[0] + viewportSize[0] - ws.x);
        float maxY = std::max(minY, viewportOrigin[1] + viewportSize[1] - ws.y);
        ImVec2 clamped(std::clamp(wp.x, minX, maxX), std::clamp(wp.y, minY, maxY));
        if (clamped.x != wp.x || clamped.y != wp.y) ImGui::SetWindowPos(clamped);
        const bool editing = play == PlayState::Edit;
        ImGui::BeginDisabled(!editing);

        auto toolBtn = [&](const char* label, EditorTool t) {
            bool on = editorTool == t;
            if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
            if (ImGui::Button(label)) editorTool = t;
            if (on) ImGui::PopStyleColor();
            ImGui::SameLine();
        };
        toolBtn("Select", EditorTool::Select);
        toolBtn("Block", EditorTool::Block);
        toolBtn("Entity", EditorTool::Entity);
        ImGui::BeginDisabled(scene.Selection().size() < 2);
        if (ImGui::Button("Carve")) CarveSelection();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!editing || !scene.PrimarySelection());
        if (ImGui::Button("Copy")) CopySelection();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!editing || !hasClipboard);
        if (ImGui::Button("Paste")) PasteClipboard();
        ImGui::EndDisabled();
        if (editorTool == EditorTool::Entity) {
            const char* entities[] = {"Rifle", "Physics Gun", "Point Light", "Spot Light", "Sun", "Camera", "Cube", "Sphere"};
            ImGui::SetNextItemWidth(125);
            ImGui::Combo("##entity", &entityPalette, entities, 8);
        }

        auto gizmoBtn = [&](const char* label, GizmoTool t) {
            bool on = tool == t;
            if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
            if (ImGui::Button(label)) tool = t;
            if (on) ImGui::PopStyleColor();
            ImGui::SameLine();
        };
        gizmoBtn("Move", GizmoTool::Move);
        gizmoBtn("Rotate", GizmoTool::Rotate);
        gizmoBtn("Scale", GizmoTool::Scale);
        if (!hideTooltips && ImGui::IsItemHovered())
            ImGui::SetTooltip("Scale: drag a face handle. Hold Alt to scale uniformly on all axes.");
        if (ImGui::Button(localSpace ? "Local" : "Global")) localSpace = !localSpace;

        ImGui::Checkbox("Grid", &rs.grid);
        ImGui::SameLine();
        ImGui::Checkbox("Snap", &snapEnabled);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(64);
        ImGui::DragFloat("##step", &snapStep, 0.05f, 0.05f, 10.0f, "%.2f m");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(64);
        ImGui::DragFloat("##angle", &angleStep, 0.5f, 1.0f, 90.0f, "%.0f deg");
        ImGui::EndDisabled();

        ImGui::Checkbox("Show Colliders", &rs.overlays);
        ImGui::SameLine();
        if (ImGui::Checkbox("Hide Tooltips", &hideTooltips) && hideTooltips) showViewportHelp = false;
        ImGui::SameLine();
        ImGui::Checkbox("Help", &showViewportHelp);
        ImGui::SetNextItemWidth(120);
        if (ImGui::SliderFloat("Arrow look speed", &arrowLookSpeed, 0.1f, 5.0f, "%.1fx")) SaveConfig();
        if (!hideTooltips) ImGui::TextDisabled("Alt: uniform scale");
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

} // namespace strata
