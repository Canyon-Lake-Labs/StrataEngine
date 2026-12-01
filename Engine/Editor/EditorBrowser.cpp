// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Project browser: folder navigation, import, rename, delete, open scenes.
#include "Editor/EditorApp.h"
#include "Assets/WeaponAsset.h"
#include "Core/Log.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>

namespace strata {

void EditorApp::DrawBrowser() {
    if (!showBrowser) return;
    if (!ImGui::Begin("Project Browser", &showBrowser)) { ImGui::End(); return; }
    if (!inProject) {
        ImGui::TextDisabled("No project open.");
        ImGui::End();
        return;
    }
    if (m_browserDir.empty()) m_browserDir = "Assets";
    fs::Path dir = project.root / m_browserDir;
    if (!fs::IsDirectory(dir)) { m_browserDir = "Assets"; dir = project.root / m_browserDir; }

    static std::string renameTarget, renameText, deleteTarget;
    static std::string newFolderName = "NewFolder";

    // Breadcrumbs / toolbar
    bool atRoot = m_browserDir == "Assets";
    ImGui::BeginDisabled(atRoot);
    if (ImGui::Button("<")) m_browserDir = fs::Path(m_browserDir).parent_path().generic_string();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextUnformatted(m_browserDir.c_str());
    ImGui::SameLine(ImGui::GetContentRegionMax().x - 190);
    if (ImGui::Button("Import...")) {
        std::string f = NativeDialog(false, false, "Import asset");
        if (!f.empty()) {
            std::string sub = m_browserDir.size() > 7 ? m_browserDir.substr(7) : std::string();
            std::string rel = AssetManager::Get().Import(f, sub);
            if (rel.empty()) STRATA_ERROR("Import failed: {}", f);
            else STRATA_INFO("Imported {} -> {}", f, rel);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("New Folder")) ImGui::OpenPopup("newfolder");
    if (ImGui::BeginPopup("newfolder")) {
        ImGui::InputText("Name", &newFolderName);
        if (ImGui::Button("Create") && !newFolderName.empty()) {
            fs::CreateDirectories(dir / newFolderName);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::Separator();

    auto entries = fs::ListDirectory(dir);
    std::sort(entries.begin(), entries.end(), [](const fs::DirEntry& a, const fs::DirEntry& b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory;
        return a.name < b.name;
    });

    ImGui::BeginChild("##files");
    for (auto& e : entries) {
        AssetKind kind = e.isDirectory ? AssetKind::Folder : ClassifyAsset(e.path);
        const char* tag = AssetKindName(kind);
        std::string label = std::string("[") + tag + "] " + e.name;
        ImGui::PushID(e.name.c_str());
        if (ImGui::Selectable(label.c_str(), false, ImGuiSelectableFlags_AllowDoubleClick)) {
            if (ImGui::IsMouseDoubleClicked(0)) {
                if (e.isDirectory) m_browserDir = (fs::Path(m_browserDir) / e.name).generic_string();
                else if (kind == AssetKind::Scene) {
                    if (play == PlayState::Edit) OpenScene(AssetManager::Get().MakeRelative(e.path));
                    else STRATA_WARN("Stop play mode before opening a scene");
                } else if (kind == AssetKind::Prefab) {
                    InstantiatePrefab(AssetManager::Get().MakeRelative(e.path));
                } else if (kind == AssetKind::Script) {
                    OpenScriptEditor(e.path);
                }
            }
        }
        if (ImGui::BeginPopupContextItem("ctx")) {
            std::string rel = AssetManager::Get().MakeRelative(e.path);
            if (kind == AssetKind::Scene && ImGui::MenuItem("Open")) OpenScene(rel);
            if (kind == AssetKind::Scene && ImGui::MenuItem("Set As Start Scene")) {
                project.startScene = rel;
                std::string err;
                if (!project.Save(&err)) STRATA_ERROR("Cannot save project: {}", err);
            }
            if (kind == AssetKind::Prefab && ImGui::MenuItem("Instantiate", nullptr, false, play == PlayState::Edit))
                InstantiatePrefab(rel);
            if (kind == AssetKind::Prefab && ImGui::MenuItem("Instantiate Under Selected", nullptr, false,
                                                             play == PlayState::Edit && scene.PrimarySelection()))
                InstantiatePrefab(rel, scene.PrimarySelection());
            if (kind == AssetKind::Script && ImGui::MenuItem("Edit Script")) OpenScriptEditor(e.path);
            if (kind == AssetKind::Weapon && play == PlayState::Edit && ImGui::MenuItem("Create Weapon Object")) {
                CreateWeaponFromAsset(rel);
            }
            GameObject* sel = scene.PrimarySelection();
            if (sel && play == PlayState::Edit && !e.isDirectory) {
                if (kind == AssetKind::Script && ImGui::MenuItem("Assign To Selected")) {
                    auto* s = sel->Get<ScriptComponent>();
                    if (!s) s = sel->Add<ScriptComponent>();
                    s->scriptPath = rel; MarkEdited();
                }
                if (kind == AssetKind::Weapon && ImGui::MenuItem("Assign To Selected")) {
                    auto* w = sel->Get<WeaponComponent>();
                    if (!w) w = sel->Add<WeaponComponent>();
                    w->weaponAssetPath = rel;
                    ResolveWeaponAsset(*w);
                    MarkEdited();
                }
                if (kind == AssetKind::Mesh && ImGui::MenuItem("Assign To Selected")) {
                    auto* m = sel->Get<MeshRenderer>();
                    if (!m) m = sel->Add<MeshRenderer>();
                    m->meshPath = rel; MarkEdited();
                }
                if (kind == AssetKind::Texture && ImGui::MenuItem("Assign To Selected")) {
                    if (auto* m = sel->Get<MeshRenderer>()) { m->material.texturePath = rel; MarkEdited(); }
                }
                if (kind == AssetKind::Audio && ImGui::MenuItem("Assign To Selected")) {
                    auto* a = sel->Get<AudioSource>();
                    if (!a) a = sel->Add<AudioSource>();
                    a->clipPath = rel; MarkEdited();
                }
            }
            if (ImGui::MenuItem("Rename")) { renameTarget = e.path.string(); renameText = e.name; ImGui::CloseCurrentPopup(); ImGui::GetStateStorage()->SetBool(ImGui::GetID("openrename"), true); }
            if (ImGui::MenuItem("Delete")) { deleteTarget = e.path.string(); ImGui::GetStateStorage()->SetBool(ImGui::GetID("opendelete"), true); }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (entries.empty()) ImGui::TextDisabled("(empty folder)");
    ImGui::EndChild();

    // Rename / delete popups live at window scope.
    ImGuiStorage* st = ImGui::GetStateStorage();
    if (st->GetBool(ImGui::GetID("openrename"))) { ImGui::OpenPopup("Rename Asset"); st->SetBool(ImGui::GetID("openrename"), false); }
    if (st->GetBool(ImGui::GetID("opendelete"))) { ImGui::OpenPopup("Delete Asset"); st->SetBool(ImGui::GetID("opendelete"), false); }
    if (ImGui::BeginPopupModal("Rename Asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputText("New name", &renameText);
        if (ImGui::Button("OK") && !renameText.empty()) {
            fs::Path from(renameTarget);
            fs::Path to = from.parent_path() / renameText;
            if (fs::Exists(to)) STRATA_ERROR("'{}' already exists", renameText);
            else if (!fs::Move(from, to)) STRATA_ERROR("Rename failed");
            else AssetManager::Get().Clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopupModal("Delete Asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Delete '%s'?", fs::FileName(fs::Path(deleteTarget)).c_str());
        ImGui::TextDisabled("This cannot be undone.");
        if (ImGui::Button("Delete")) {
            fs::Path p(deleteTarget);
            // Only ever delete inside the project's Assets folder.
            if (fs::Relative(p, project.AssetsDir()).rfind("..", 0) == 0) STRATA_ERROR("Refusing to delete outside Assets");
            else if (!fs::RemoveRecursive(p)) STRATA_ERROR("Delete failed");
            else AssetManager::Get().Clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::End();
}

} // namespace strata
