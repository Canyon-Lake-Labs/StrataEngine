// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Scene/object inspector window and the remote runtime inspection server hookup.
#include "Editor/EditorApp.h"
#include "Core/Log.h"
#include "Scene/SceneInspect.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <functional>

namespace strata {

void EditorApp::PollDebugServer() {
    debugServer.Poll();
}

static void DrawNode(Scene& scene, GameObject* o, const std::string& filter) {
    bool selected = false;
    for (const UUID& s : scene.Selection()) if (s == o->id) selected = true;
    ImGuiTreeNodeFlags fl = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (o->transform.children.empty()) fl |= ImGuiTreeNodeFlags_Leaf;
    if (selected) fl |= ImGuiTreeNodeFlags_Selected;
    if (!o->ActiveInHierarchy()) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::PushID(o->id.ToString().c_str());
    bool open = ImGui::TreeNodeEx(o->name.c_str(), fl);
    if (ImGui::IsItemClicked()) scene.Select(o);
    if (open) {
        for (auto* c : o->transform.children) if (c) DrawNode(scene, c, filter);
        ImGui::TreePop();
    }
    ImGui::PopID();
    if (!o->ActiveInHierarchy()) ImGui::PopStyleColor();
}

void EditorApp::DrawSceneInspector() {
    if (!showSceneInspector) return;
    if (!ImGui::Begin("Scene Inspector", &showSceneInspector)) { ImGui::End(); return; }

    // Remote runtime inspection: read-only HTTP/JSON server on loopback.
    ImGui::SeparatorText("Remote inspection");
    if (!debugServer.Running()) {
        ImGui::SetNextItemWidth(90);
        ImGui::InputInt("Port", &debugPort, 0, 0);
        ImGui::SameLine();
        if (ImGui::Button("Start server")) {
            Scene* sc = &scene;
            if (debugServer.Start(debugPort, [sc](const std::string& p) { return DebugRoute(p, sc); }))
                STRATA_INFO("Debug server on http://127.0.0.1:{}/", debugServer.Port());
            else
                STRATA_ERROR("Debug server could not start on port {}", debugPort);
        }
        ImGui::TextDisabled("Serves /stats /errors /scene /object/<id> (loopback only, read-only).");
    } else {
        ImGui::Text("http://127.0.0.1:%d/   served %d", debugServer.Port(), debugServer.Served());
        ImGui::SameLine();
        if (ImGui::Button("Stop server")) debugServer.Stop();
    }

    ImGui::SeparatorText("Scene");
    ImGui::Text("%d objects", (int)scene.ObjectCount());
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##insfilter", "Filter by name...", &inspectFilter);

    float h = ImGui::GetContentRegionAvail().y * 0.5f;
    if (ImGui::BeginChild("##instree", {0, h}, ImGuiChildFlags_Borders)) {
        if (inspectFilter.empty()) {
            for (auto* r : scene.Roots()) DrawNode(scene, r, inspectFilter);
        } else {
            std::string f = inspectFilter;
            for (auto& ch : f) ch = (char)std::tolower((unsigned char)ch);
            for (auto& up : scene.Objects()) {
                std::string n = up->name;
                for (auto& ch : n) ch = (char)std::tolower((unsigned char)ch);
                if (n.find(f) == std::string::npos) continue;
                bool sel = !scene.Selection().empty() && scene.Selection().back() == up->id;
                ImGui::PushID(up->id.ToString().c_str());
                if (ImGui::Selectable(up->name.c_str(), sel)) scene.Select(up.get());
                ImGui::PopID();
            }
        }
    }
    ImGui::EndChild();

    ImGui::SeparatorText("Object");
    if (scene.Selection().empty()) {
        ImGui::TextDisabled("Select an object to inspect it.");
    } else {
        Json j = ObjectJson(scene, scene.Selection().back().ToString());
        if (j.is_null()) ImGui::TextDisabled("Selection no longer exists.");
        else {
            ImGui::Text("%s", j.value("name", "").c_str());
            ImGui::TextDisabled("%s", j.value("id", "").c_str());
            ImGui::Text("Active: %s (in hierarchy: %s)", j.value("active", false) ? "yes" : "no",
                        j.value("activeInHierarchy", false) ? "yes" : "no");
            if (j.contains("worldPosition")) {
                auto& p = j["worldPosition"];
                ImGui::Text("World position: %.2f, %.2f, %.2f", p[0].get<float>(), p[1].get<float>(), p[2].get<float>());
            }
            ImGui::Text("Children: %d", j.value("children", 0));
            if (GameObject* o = scene.FindById(scene.Selection().back())) {
                std::string comps;
                for (const auto& c : ComponentNames(scene, *o)) comps += (comps.empty() ? "" : ", ") + c;
                ImGui::TextWrapped("Components: %s", comps.empty() ? "(none)" : comps.c_str());
            }
            if (ImGui::CollapsingHeader("Raw data") && j.contains("data")) {
                std::string dump = j["data"].dump(2);
                ImGui::InputTextMultiline("##raw", &dump, {-1, 140}, ImGuiInputTextFlags_ReadOnly);
            }
        }
    }
    ImGui::End();
}

} // namespace strata
