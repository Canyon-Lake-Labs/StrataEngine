// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Hierarchy panel: tree, search, rename, reparent by drag and drop, visibility/active toggles.
#include "Editor/EditorApp.h"
#include <imgui.h>
#include <algorithm>
#include <cctype>

namespace strata {

namespace {

std::string Lower(std::string s) {
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

struct HierarchyCtx {
    EditorApp* app;
    std::string filter;
    UUID renaming = UUID(0);
    bool renameFocus = false;
    char renameBuf[128] = {};
    GameObject* reparentObj = nullptr;
    GameObject* reparentTo = nullptr;
    bool doReparent = false;
    GameObject* deleteObj = nullptr;
    GameObject* dupObj = nullptr;
};

bool Matches(const GameObject* o, const std::string& f) {
    if (f.empty()) return true;
    if (Lower(o->name).find(f) != std::string::npos) return true;
    for (auto* c : o->transform.children) if (Matches(c, f)) return true;
    return false;
}

// Lists Assets/Prefabs/*.strprefab; picking one instantiates it under `parent`.
void DrawPrefabList(EditorApp& app, GameObject* parent) {
    int n = 0;
    for (auto& e : fs::ListDirectory(app.project.AssetsDir() / "Prefabs")) {
        if (e.isDirectory || ClassifyAsset(e.path) != AssetKind::Prefab) continue;
        ++n;
        if (ImGui::MenuItem(e.name.c_str())) app.InstantiatePrefab(AssetManager::Get().MakeRelative(e.path), parent);
    }
    if (!n) ImGui::TextDisabled("No prefabs in Assets/Prefabs");
}

void DrawNode(HierarchyCtx& c, GameObject* o) {
    EditorApp& app = *c.app;
    if (!Matches(o, c.filter)) return;
    bool editing = app.play == PlayState::Edit;
    ImGui::PushID((int)(o->id.Value() & 0x7fffffff) ^ (int)(o->id.Value() >> 32));

    ImGuiTreeNodeFlags f = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth |
                           ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_FramePadding;
    if (o->transform.children.empty() && !o->isFolder) f |= ImGuiTreeNodeFlags_Leaf;
    if (app.scene.IsSelected(o)) f |= ImGuiTreeNodeFlags_Selected;

    bool dim = !o->active || !o->ActiveInHierarchy();
    if (dim) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    else if (o->isFolder) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.78f, 0.35f, 1.0f));

    if (app.pendingRename == o->id && editing) {
        c.renaming = o->id;
        c.renameFocus = true;
        std::snprintf(c.renameBuf, sizeof c.renameBuf, "%s", o->name.c_str());
        app.pendingRename = UUID(0);
    }

    bool renamingThis = c.renaming == o->id;
    bool open;
    if (renamingThis) {
        open = ImGui::TreeNodeEx("##n", f, "%s", "");
        ImGui::SameLine();
        if (c.renameFocus) { ImGui::SetKeyboardFocusHere(); c.renameFocus = false; }
        ImGui::SetNextItemWidth(-60);
        if (ImGui::InputText("##rename", c.renameBuf, sizeof c.renameBuf,
                             ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
            if (c.renameBuf[0]) { o->name = c.renameBuf; app.MarkEdited(); }
            c.renaming = UUID(0);
        } else if (ImGui::IsItemDeactivated()) {
            c.renaming = UUID(0);
        }
    } else {
        open = ImGui::TreeNodeEx("##n", f, "%s%s", o->isFolder ? "[F] " : "", o->name.c_str());
    }
    if (dim || o->isFolder) ImGui::PopStyleColor();

    if (ImGui::IsItemClicked(0) && !ImGui::IsItemToggledOpen())
        app.scene.Select(o, ImGui::GetIO().KeyCtrl);
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0) && editing) {
        c.renaming = o->id;
        c.renameFocus = true;
        std::snprintf(c.renameBuf, sizeof c.renameBuf, "%s", o->name.c_str());
    }

    // Drag & drop reparenting
    if (editing) {
        if (ImGui::BeginDragDropSource()) {
            uint64_t v = o->id.Value();
            ImGui::SetDragDropPayload("STRATA_OBJ", &v, sizeof v);
            ImGui::TextUnformatted(o->name.c_str());
            ImGui::EndDragDropSource();
        }
        if (ImGui::BeginDragDropTarget()) {
            if (auto* p = ImGui::AcceptDragDropPayload("STRATA_OBJ")) {
                uint64_t v = *(const uint64_t*)p->Data;
                GameObject* src = app.scene.FindById(UUID(v));
                // Only folders are grouping targets. Dropping an object onto an
                // arbitrary mesh used to reparent it and inherit the target's
                // scale/rotation, which made the moved object look deformed.
                if (src && src != o && !o->IsDescendantOf(src) && o->isFolder) {
                    c.reparentObj = src; c.reparentTo = o; c.doReparent = true;
                }
            }
            ImGui::EndDragDropTarget();
        }
    }

    // Per-row toggles on the right
    float x = ImGui::GetWindowContentRegionMax().x - 44;
    ImGui::SameLine(x);
    if (ImGui::SmallButton(o->visible ? "V" : "-")) { o->visible = !o->visible; app.MarkEdited(); }
    if (!app.hideTooltips && ImGui::IsItemHovered()) ImGui::SetTooltip("Visible in viewport");
    ImGui::SameLine();
    if (ImGui::SmallButton(o->active ? "A" : "x")) { o->active = !o->active; app.MarkEdited(); }
    if (!app.hideTooltips && ImGui::IsItemHovered()) ImGui::SetTooltip("Active");

    if (ImGui::BeginPopupContextItem("ctx")) {
        if (!app.scene.IsSelected(o)) app.scene.Select(o);
        if (ImGui::MenuItem("Rename", "dbl-click", false, editing)) {
            c.renaming = o->id; c.renameFocus = true;
            std::snprintf(c.renameBuf, sizeof c.renameBuf, "%s", o->name.c_str());
        }
        if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, editing)) c.dupObj = o;
        if (ImGui::MenuItem("Delete", "Del", false, editing)) c.deleteObj = o;
        if (ImGui::MenuItem("Unparent", nullptr, false, editing && o->transform.parent)) {
            c.reparentObj = o; c.reparentTo = nullptr; c.doReparent = true;
        }
        if (ImGui::MenuItem("Create Prefab from Selection", nullptr, false, editing && app.inProject)) app.CreatePrefabFromSelection();
        if (ImGui::BeginMenu("Instantiate Prefab", editing && app.inProject)) {
            DrawPrefabList(app, o);
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Create Child", nullptr, false, editing)) {
            auto* ch = app.scene.CreateObject(app.scene.UniqueName("GameObject"), o);
            app.scene.Select(ch);
            app.MarkEdited();
        }
        ImGui::EndPopup();
    }

    if (open) {
        auto kids = o->transform.children; // copy: reparenting is deferred but be safe
        for (auto* ch : kids) DrawNode(c, ch);
        ImGui::TreePop();
    }
    ImGui::PopID();
}

} // namespace

void EditorApp::DrawHierarchy() {
    if (!showHierarchy) return;
    if (!ImGui::Begin("Hierarchy", &showHierarchy)) { ImGui::End(); return; }
    static HierarchyCtx ctx;
    ctx.app = this;
    bool editing = play == PlayState::Edit;

    static char search[96] = "";
    ImGui::SetNextItemWidth(-60);
    ImGui::InputTextWithHint("##search", "Search...", search, sizeof search);
    ImGui::SameLine();
    ImGui::BeginDisabled(!inProject || !editing);
    if (ImGui::Button("+ New")) ImGui::OpenPopup("create_menu");
    ImGui::EndDisabled();
    if (ImGui::BeginPopup("create_menu")) {
        if (ImGui::MenuItem("Empty")) CreateObject("empty");
        if (ImGui::MenuItem("New Folder")) CreateObject("folder");
        ImGui::Separator();
        if (ImGui::MenuItem("Cube")) CreateObject("cube");
        if (ImGui::MenuItem("Sphere")) CreateObject("sphere");
        if (ImGui::MenuItem("Cylinder")) CreateObject("cylinder");
        if (ImGui::MenuItem("Plane")) CreateObject("plane");
        ImGui::Separator();
        if (ImGui::MenuItem("Directional Light")) CreateObject("light_dir");
        if (ImGui::MenuItem("Point Light")) CreateObject("light_point");
        if (ImGui::MenuItem("Spot Light")) CreateObject("light_spot");
        if (ImGui::MenuItem("Camera")) CreateObject("camera");
        ImGui::EndPopup();
    }
    ctx.filter = Lower(search);
    ImGui::Separator();

    ImGui::BeginChild("##tree");
    for (auto* r : scene.Roots()) DrawNode(ctx, r);
    // Drop onto empty space -> unparent
    ImVec2 rest = ImGui::GetContentRegionAvail();
    ImGui::InvisibleButton("##empty", ImVec2(std::max(rest.x, 1.0f), std::max(rest.y, 24.0f)));
    if (editing && ImGui::BeginDragDropTarget()) {
        if (auto* p = ImGui::AcceptDragDropPayload("STRATA_OBJ")) {
            if (auto* src = scene.FindById(UUID(*(const uint64_t*)p->Data))) {
                ctx.reparentObj = src; ctx.reparentTo = nullptr; ctx.doReparent = true;
            }
        }
        ImGui::EndDragDropTarget();
    }
    if (ImGui::IsItemClicked(0)) scene.ClearSelection();
    if (inProject && editing && ImGui::BeginPopupContextItem("##emptyctx")) {
        if (ImGui::MenuItem("Create Empty")) CreateObject("empty");
        if (ImGui::MenuItem("New Folder")) CreateObject("folder");
        if (ImGui::MenuItem("Create Cube")) CreateObject("cube");
        if (ImGui::BeginMenu("Instantiate Prefab")) {
            DrawPrefabList(*this, nullptr);
            ImGui::EndMenu();
        }
        ImGui::EndPopup();
    }
    ImGui::EndChild();

    if (ctx.doReparent && ctx.reparentObj) {
        scene.SetParent(ctx.reparentObj, ctx.reparentTo);
        MarkEdited();
    }
    if (ctx.dupObj) DuplicateSelection();
    if (ctx.deleteObj) DeleteSelection();
    ctx.reparentObj = ctx.reparentTo = ctx.deleteObj = ctx.dupObj = nullptr;
    ctx.doReparent = false;
    ImGui::End();
}

} // namespace strata
