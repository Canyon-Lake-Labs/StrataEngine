// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Lightweight built-in script editor for Lua and the GDScript-style frontend.
#include "Editor/EditorApp.h"
#include "Core/Log.h"
#include "Scripting/GDScript.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

namespace strata {

void EditorApp::OpenScriptEditor(const fs::Path& path) {
    if (!fs::IsFile(path)) {
        STRATA_ERROR("Cannot edit missing script '{}'", path.string());
        return;
    }
    scriptEditorPath = path.string();
    scriptEditorText = fs::ReadText(path);
    scriptEditorStatus.clear();
    scriptEditorDirty = false;
    showScriptEditor = true;
}

void EditorApp::DrawScriptEditor() {
    if (!showScriptEditor) return;
    ImGui::SetNextWindowSize(ImVec2(760, 620), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Script Editor", &showScriptEditor)) {
        ImGui::End();
        return;
    }

    ImGui::TextUnformatted(scriptEditorPath.c_str());
    if (scriptEditorDirty) { ImGui::SameLine(); ImGui::TextColored(ImVec4(1, 0.7f, 0.2f, 1), "* unsaved"); }
    ImGui::Separator();

    std::string ext = fs::Extension(scriptEditorPath);
    bool gdscript = ext == "gd" || ext == "gds";

    bool save = false, reload = false, validate = false;
    if (ImGui::Button("Save")) save = true;
    ImGui::SameLine();
    if (ImGui::Button("Reload")) reload = true;
    ImGui::SameLine();
    if (ImGui::Button(gdscript ? "Check GDScript" : "Check Lua")) validate = true;
    ImGui::SameLine();
    ImGui::TextDisabled(gdscript ? "Godot-style subset -> Lua backend" : "Lua 5.4");

    if (reload) {
        scriptEditorText = fs::ReadText(fs::Path(scriptEditorPath));
        scriptEditorDirty = false;
        scriptEditorStatus = "Reloaded from disk.";
    }
    if (save) {
        if (fs::WriteText(scriptEditorPath, scriptEditorText)) {
            scriptEditorDirty = false;
            scriptEditorStatus = "Saved.";
            STRATA_INFO("Saved script '{}'", scriptEditorPath);
        } else {
            scriptEditorStatus = "Save failed.";
        }
    }
    if (validate) {
        if (gdscript) {
            std::string err;
            std::string converted = GDScriptToLua(scriptEditorText, &err);
            scriptEditorStatus = err.empty() ? "GDScript translation OK (" + std::to_string(converted.size()) + " Lua bytes)."
                                             : "GDScript error: " + err;
        } else {
            scriptEditorStatus = "Lua syntax is checked when Play starts.";
        }
    }

    if (!scriptEditorStatus.empty()) {
        ImVec4 col = scriptEditorStatus.find("error") != std::string::npos || scriptEditorStatus.find("failed") != std::string::npos
                         ? ImVec4(1, 0.4f, 0.35f, 1) : ImVec4(0.55f, 0.9f, 0.65f, 1);
        ImGui::TextColored(col, "%s", scriptEditorStatus.c_str());
    }

    ImGui::Separator();
    float footer = ImGui::GetFrameHeightWithSpacing() + 6.0f;
    if (ImGui::InputTextMultiline("##code", &scriptEditorText, ImVec2(-1, -footer),
                                  ImGuiInputTextFlags_AllowTabInput)) {
        scriptEditorDirty = true;
    }
    ImGui::TextDisabled("Tip: attach this script in the Inspector or right-click it in the Project Browser.");
    ImGui::End();
}

} // namespace strata
