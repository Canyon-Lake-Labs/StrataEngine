// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Start screen: recent projects, create from template, open by path.
#include "Editor/EditorApp.h"
#include "Core/Log.h"
#include <imgui.h>
#include <algorithm>
#include <cstring>

namespace strata {

void EditorApp::DrawProjectManager() {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    // WorkPos can lag the main menu bar's inset (notably on web), which tucks the header under the bar.
    float top = std::max(vp->WorkPos.y, ImGui::GetFrameHeight());
    ImGui::SetNextWindowPos({vp->WorkPos.x, top});
    ImGui::SetNextWindowSize({vp->WorkSize.x, vp->Pos.y + vp->Size.y - top});
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking |
                          ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("##projectmanager", nullptr, fl);
    ImGui::SetWindowFontScale(1.8f);
    ImGui::TextColored({accent[0], accent[1], accent[2], 1}, "STRATA ENGINE");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::TextDisabled("Canyon Lake Labs  -  version %s", STRATA_VERSION);
    ImGui::Separator();

    if (m_pmDir[0] == 0) {
        std::string d = fs::Join(fs::UserDataDirectory(), "Projects").string();
        std::strncpy(m_pmDir, d.c_str(), sizeof(m_pmDir) - 1);
    }

    ImGui::Columns(2, "pm", true);
    ImGui::TextUnformatted("Recent Projects");
    ImGui::BeginChild("##recent", {0, -ImGui::GetFrameHeightWithSpacing() * 4});
    auto recent = LoadRecentProjects();
    if (recent.empty()) ImGui::TextDisabled("No recent projects.");
    for (auto& r : recent) {
        bool exists = fs::Exists(r);
        ImGui::PushID(r.c_str());
        ImGui::BeginDisabled(!exists);
        if (ImGui::Selectable((fs::Stem(r) + (exists ? "" : "  (missing)")).c_str(), false,
                              ImGuiSelectableFlags_AllowDoubleClick) && ImGui::IsMouseDoubleClicked(0)) {
            if (!OpenProject(r)) m_pmError = "Could not open " + r;
        }
        ImGui::EndDisabled();
        ImGui::TextDisabled("%s", r.c_str());
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::TextUnformatted("Open project file (.strataproj)");
    ImGui::SetNextItemWidth(-130);
    ImGui::InputText("##open", m_pmOpen, sizeof(m_pmOpen));
#ifndef __EMSCRIPTEN__
    ImGui::SameLine();
    if (ImGui::Button("Browse...")) {
        std::string f = NativeDialog(false, false, "Open Strata project");
        if (!f.empty()) std::strncpy(m_pmOpen, f.c_str(), sizeof(m_pmOpen) - 1);
    }
#endif
    ImGui::SameLine();
    if (ImGui::Button("Open") && m_pmOpen[0]) {
        if (!OpenProject(m_pmOpen)) m_pmError = std::string("Could not open ") + m_pmOpen;
        else m_pmError.clear();
    }

    ImGui::NextColumn();
    ImGui::TextUnformatted("New Project");
    const auto& templates = ProjectTemplates();
    for (int i = 0; i < (int)templates.size(); ++i) {
        ImGui::PushID(i);
        if (ImGui::Selectable(templates[i].title, m_pmTemplate == i)) m_pmTemplate = i;
        ImGui::TextDisabled("  %s", templates[i].description);
        ImGui::PopID();
    }
    ImGui::Spacing();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("Name", m_pmName, sizeof(m_pmName));
    ImGui::SetNextItemWidth(-130);
    ImGui::InputText("Folder", m_pmDir, sizeof(m_pmDir));
#ifndef __EMSCRIPTEN__
    ImGui::SameLine();
    if (ImGui::Button("Choose...")) {
        std::string d = NativeDialog(false, true, "Project parent folder");
        if (!d.empty()) std::strncpy(m_pmDir, d.c_str(), sizeof(m_pmDir) - 1);
    }
#endif
    if (ImGui::Button("Create Project", {160, 0})) {
        if (!m_pmName[0]) m_pmError = "Enter a project name";
        else if (m_pmTemplate < 0 || m_pmTemplate >= (int)templates.size()) m_pmError = "Select a template";
        else if (!CreateProject(m_pmDir, m_pmName, templates[m_pmTemplate].id))
            m_pmError = "Could not create project (does the folder already hold one?)";
        else m_pmError.clear();
    }
    ImGui::Columns(1);
    if (!m_pmError.empty()) ImGui::TextColored({1, 0.4f, 0.4f, 1}, "%s", m_pmError.c_str());
#ifndef __EMSCRIPTEN__
    if (!NativeDialogAvailable()) ImGui::TextDisabled("No native file dialog found (zenity/kdialog); type paths manually.");
#endif
    ImGui::End();
}

} // namespace strata
