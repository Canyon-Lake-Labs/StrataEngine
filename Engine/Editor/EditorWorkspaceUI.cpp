// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/EditorApp.h"
#include "Editor/EditorWorkspace.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include <imgui.h>
#include <algorithm>

namespace strata {

static fs::Path WorkspaceDir() { return fs::Join(fs::UserDataDirectory(), "workspaces"); }

static std::vector<std::string> CustomWorkspaces() {
    std::vector<std::string> out;
    for (const auto& e : fs::ListDirectory(WorkspaceDir()))
        if (!e.isDirectory && e.name.size() > 4 && e.name.substr(e.name.size() - 4) == ".ini")
            out.push_back(e.name.substr(0, e.name.size() - 4));
    std::sort(out.begin(), out.end());
    return out;
}

void EditorApp::ApplyWorkspace(const std::string& name) {
    if (const WorkspacePreset* p = FindWorkspacePreset(name)) {
        pendingPreset = p->name;
        resetLayoutNext = true;
        showHierarchy = p->left > 0; showInspector = p->right > 0; showBrowser = p->bottom > 0;
        console.open = p->console;
        showStats = p->stats;
        activeWorkspace = p->name;
        return;
    }
    std::string safe = SanitizeWorkspaceName(name);
    fs::Path ini = fs::Join(WorkspaceDir(), safe + ".ini");
    if (safe.empty() || !fs::Exists(ini)) { STRATA_WARN("Workspace '%s' not found", name.c_str()); return; }
    pendingLayoutIni = fs::ReadText(ini);
    std::string flags = fs::ReadText(fs::Join(WorkspaceDir(), safe + ".cfg"));
    auto flag = [&](const char* key, bool& out) {
        size_t at = flags.find(std::string(key) + "=");
        if (at != std::string::npos && at + 2 < flags.size()) out = flags[at + 2] == '1';
    };
    flag("h", showHierarchy); flag("i", showInspector); flag("b", showBrowser);
    flag("c", console.open); flag("s", showStats);
    activeWorkspace = safe;
}

bool EditorApp::SaveWorkspace(const std::string& name) {
    std::string safe = SanitizeWorkspaceName(name);
    if (safe.empty()) { STRATA_WARN("Workspace name needs letters or digits"); return false; }
    if (FindWorkspacePreset(safe)) { STRATA_WARN("'%s' is a built-in workspace; pick another name", safe.c_str()); return false; }
    fs::CreateDirectories(WorkspaceDir());
    std::string flags = std::string("h=") + (showHierarchy ? "1" : "0") + "\ni=" + (showInspector ? "1" : "0") +
                        "\nb=" + (showBrowser ? "1" : "0") + "\nc=" + (console.open ? "1" : "0") +
                        "\ns=" + (showStats ? "1" : "0") + "\n";
    bool ok = fs::WriteText(fs::Join(WorkspaceDir(), safe + ".ini"), ImGui::SaveIniSettingsToMemory()) &&
              fs::WriteText(fs::Join(WorkspaceDir(), safe + ".cfg"), flags);
    if (!ok) { STRATA_ERROR("Could not save workspace '%s'", safe.c_str()); return false; }
    activeWorkspace = safe;
    STRATA_INFO("Saved workspace '%s'", safe.c_str());
    return true;
}

void EditorApp::DrawWorkspaceMenu() {
    for (const auto& p : WorkspacePresets()) {
        if (ImGui::MenuItem(p.name, nullptr, activeWorkspace == p.name)) ApplyWorkspace(p.name);
        if (ImGui::IsItemHovered() && !hideTooltips) ImGui::SetTooltip("%s", p.description);
    }
    auto custom = CustomWorkspaces();
    if (!custom.empty()) {
        ImGui::Separator();
        for (const auto& n : custom) {
            if (ImGui::MenuItem(n.c_str(), nullptr, activeWorkspace == n)) ApplyWorkspace(n);
        }
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Reset Layout")) ApplyWorkspace(FindWorkspacePreset(activeWorkspace) ? activeWorkspace : "General");
    if (ImGui::BeginMenu("Save Current Layout As...")) {
        ImGui::SetNextItemWidth(180);
        bool enter = ImGui::InputTextWithHint("##wsname", "Workspace name", workspaceNameBuf, sizeof workspaceNameBuf,
                                              ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::Button("Save") || enter) {
            if (SaveWorkspace(workspaceNameBuf)) { workspaceNameBuf[0] = 0; ImGui::CloseCurrentPopup(); }
        }
        ImGui::EndMenu();
    }
    if (!custom.empty() && ImGui::BeginMenu("Delete Workspace")) {
        for (const auto& n : custom)
            if (ImGui::MenuItem(n.c_str())) {
                fs::Remove(fs::Join(WorkspaceDir(), n + ".ini"));
                fs::Remove(fs::Join(WorkspaceDir(), n + ".cfg"));
                if (activeWorkspace == n) activeWorkspace = "General";
            }
        ImGui::EndMenu();
    }
}

} // namespace strata
