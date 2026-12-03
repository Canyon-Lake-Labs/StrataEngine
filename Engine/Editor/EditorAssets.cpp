// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Asset Browser window: folders, search, filters, thumbnails, inspector, import settings, reports.
#include "Editor/EditorApp.h"
#include "Assets/AssetManager.h"
#include "Assets/AssetTools.h"
#include "Core/Log.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>
#include <cstdio>

namespace strata {

struct EditorApp::AssetBrowserState {
    AssetDatabase db;
    AssetHistory history;
    fs::Path loadedRoot;
    bool dirty = true;
    std::string folder = "Assets";
    std::string search;
    bool favoritesOnly = false, recursive = true, grid = true;
    float thumb = 72.0f;
    bool typeOn[14] = {};            // indexed by AssetType; none on = all
    std::string selected;
    AssetMeta meta;                  // inspector copy of the selected asset's sidecar
    ModelInfo model;
    bool metaLoaded = false;
    std::string tagInput;
    int reportKind = 0;              // 0 none 1 validate 2 duplicates 3 missing 4 unused 5 reimport
    std::vector<AssetIssue> issues;
    std::vector<std::vector<std::string>> dupes;
    std::vector<std::string> list;
    std::string deleteTarget;
    std::string lastImportMsg;
};

namespace {
const AssetType kFilterTypes[] = {AssetType::Model, AssetType::Texture, AssetType::Audio, AssetType::Font,
                                  AssetType::Scene, AssetType::Prefab, AssetType::Script, AssetType::Material,
                                  AssetType::UI, AssetType::Weapon, AssetType::Shader, AssetType::Data};

ImU32 TypeColor(AssetType t) {
    switch (t) {
        case AssetType::Model:    return IM_COL32(90, 150, 220, 255);
        case AssetType::Texture:  return IM_COL32(110, 190, 120, 255);
        case AssetType::Audio:    return IM_COL32(220, 160, 70, 255);
        case AssetType::Font:     return IM_COL32(180, 120, 200, 255);
        case AssetType::Scene:    return IM_COL32(220, 100, 100, 255);
        case AssetType::Prefab:   return IM_COL32(100, 200, 200, 255);
        case AssetType::Script:   return IM_COL32(200, 200, 100, 255);
        default:                  return IM_COL32(140, 140, 150, 255);
    }
}

std::string HumanSize(uint64_t b) {
    char buf[32];
    if (b < 1024) std::snprintf(buf, sizeof buf, "%llu B", (unsigned long long)b);
    else if (b < 1024 * 1024) std::snprintf(buf, sizeof buf, "%.1f KB", b / 1024.0);
    else std::snprintf(buf, sizeof buf, "%.1f MB", b / (1024.0 * 1024.0));
    return buf;
}
} // namespace

void EditorApp::DrawAssetBrowser() {
    if (!showAssets) return;
    if (!ImGui::Begin("Asset Browser", &showAssets)) { ImGui::End(); return; }
    if (!inProject) { ImGui::TextDisabled("No project open."); ImGui::End(); return; }
    if (!m_assets) m_assets = std::make_shared<AssetBrowserState>();
    AssetBrowserState& S = *m_assets;
    if (S.loadedRoot != project.root) {
        if (!S.loadedRoot.empty()) S.history.Save(S.loadedRoot);
        S.loadedRoot = project.root;
        S.history.Clear(); S.history.Load(project.root);
        S.selected.clear(); S.metaLoaded = false; S.reportKind = 0; S.dirty = true;
        S.folder = "Assets";
    }
    if (S.dirty) { S.db.Scan(project.root); S.dirty = false; if (!S.selected.empty() && !S.db.Find(S.selected)) { S.selected.clear(); S.metaLoaded = false; } }

    auto select = [&](const std::string& ref) {
        S.selected = ref; S.metaLoaded = false; S.model = ModelInfo{};
        const AssetEntry* e = S.db.Find(ref);
        if (!e) return;
        fs::Path abs = project.root / ref;
        S.meta = LoadMeta(abs); S.metaLoaded = true;
        if (e->type == AssetType::Model) S.model = InspectModelFile(abs);
    };
    auto openAsset = [&](const AssetEntry& e) {
        S.history.Push(e.ref); S.history.Save(project.root);
        if (e.type == AssetType::Scene && play == PlayState::Edit) OpenScene(e.ref);
        else if (e.type == AssetType::Script || e.type == AssetType::Shader) OpenScriptEditor(project.root / e.ref);
        else if (e.type == AssetType::Prefab) InstantiatePrefab(e.ref);
    };
    auto saveMeta = [&]() {
        if (S.selected.empty()) return;
        SaveMeta(project.root / S.selected, S.meta);
        S.dirty = true;
    };

    // ---- Toolbar
    if (ImGui::Button("Refresh")) { S.dirty = true; if (!S.selected.empty()) select(S.selected); }
    ImGui::SameLine();
    if (ImGui::Button("Import...")) {
        std::string f = NativeDialog(false, false, "Import asset");
        if (!f.empty()) {
            auto r = BatchImport(project.root, {f});
            for (auto& x : r) { if (x.ok) { STRATA_INFO("Imported {} -> {}", x.source, x.ref); S.lastImportMsg = "Imported " + x.ref; select(x.ref); } else STRATA_ERROR("Import failed: {} ({})", x.source, x.error); }
            S.dirty = true;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Import Folder...")) {
        std::string f = NativeDialog(false, true, "Import every supported file in folder");
        if (!f.empty()) {
            auto files = CollectImportable(f, true);
            auto r = BatchImport(project.root, files);
            int ok = 0, bad = 0;
            for (auto& x : r) { if (x.ok) ++ok; else { ++bad; STRATA_ERROR("Import failed: {} ({})", x.source, x.error); } }
            S.lastImportMsg = "Batch import: " + std::to_string(ok) + " imported, " + std::to_string(bad) + " failed";
            STRATA_INFO("{}", S.lastImportMsg);
            S.dirty = true;
        }
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(180);
    ImGui::InputTextWithHint("##asearch", "Search name, path or tag", &S.search);
    ImGui::SameLine(); ImGui::Checkbox("Favorites", &S.favoritesOnly);
    ImGui::SameLine(); ImGui::Checkbox("Subfolders", &S.recursive);
    ImGui::SameLine();
    if (ImGui::Button(S.grid ? "List" : "Grid")) S.grid = !S.grid;
    if (S.grid) { ImGui::SameLine(); ImGui::SetNextItemWidth(90); ImGui::SliderFloat("##th", &S.thumb, 40, 160, "%.0f"); }
    if (!S.lastImportMsg.empty()) { ImGui::SameLine(); ImGui::TextDisabled("%s", S.lastImportMsg.c_str()); }

    // ---- Type filter chips
    for (AssetType t : kFilterTypes) {
        bool& on = S.typeOn[(int)t];
        ImGui::PushStyleColor(ImGuiCol_Button, on ? ImGui::ColorConvertU32ToFloat4(TypeColor(t)) : ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        if (ImGui::SmallButton(AssetTypeName(t))) on = !on;
        ImGui::PopStyleColor();
        ImGui::SameLine();
    }
    ImGui::NewLine();
    ImGui::Separator();

    // ---- Query
    AssetQuery q;
    q.text = S.search; q.favoritesOnly = S.favoritesOnly; q.folder = S.folder; q.recursive = S.recursive;
    for (AssetType t : kFilterTypes) if (S.typeOn[(int)t]) q.types.push_back(t);
    std::vector<AssetEntry> shown = S.db.Search(q);

    const float totalW = ImGui::GetContentRegionAvail().x;
    const float leftW = 170.0f, rightW = std::min(300.0f, totalW * 0.32f);

    // ---- Left: folders, recents
    ImGui::BeginChild("##afolders", ImVec2(leftW, 0), true);
    ImGui::TextDisabled("Folders");
    if (ImGui::Selectable("Assets", S.folder == "Assets")) S.folder = "Assets";
    for (const std::string& f : S.db.Folders()) {
        int depth = (int)std::count(f.begin(), f.end(), '/') - 1;
        if (depth < 0) depth = 0;
        ImGui::Indent(10.0f * depth);
        std::string leaf = f.substr(f.find_last_of('/') + 1);
        if (ImGui::Selectable((leaf + "##f" + f).c_str(), S.folder == f)) S.folder = f;
        ImGui::Unindent(10.0f * depth);
    }
    ImGui::Separator();
    ImGui::TextDisabled("Recent");
    for (const std::string& r : S.history.Recent()) {
        const AssetEntry* e = S.db.Find(r);
        if (!e) continue;
        if (ImGui::Selectable((e->name + "##r" + r).c_str(), S.selected == r)) select(r);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", r.c_str());
    }
    ImGui::EndChild();
    ImGui::SameLine();

    // ---- Center: tabs (Assets / Reports)
    ImGui::BeginChild("##acenter", ImVec2(totalW - leftW - rightW - 16.0f, 0), false);
    if (ImGui::BeginTabBar("##atabs")) {
        if (ImGui::BeginTabItem("Assets")) {
            ImGui::TextDisabled("%s  -  %d shown", S.folder.c_str(), (int)shown.size());
            ImGui::BeginChild("##agrid", ImVec2(0, 0), false);
            const float cell = S.grid ? S.thumb + 14.0f : 0.0f;
            int perRow = S.grid ? std::max(1, (int)(ImGui::GetContentRegionAvail().x / cell)) : 1;
            int col = 0;
            for (const AssetEntry& e : shown) {
                ImGui::PushID(e.ref.c_str());
                bool sel = S.selected == e.ref, activated = false, clicked = false;
                if (S.grid) {
                    ImGui::BeginGroup();
                    ImVec2 sz(S.thumb, S.thumb);
                    ImVec2 p = ImGui::GetCursorScreenPos();
                    ImDrawList* dl = ImGui::GetWindowDrawList();
                    ImGui::InvisibleButton("##t", sz);
                    clicked = ImGui::IsItemClicked(0);
                    activated = ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0);
                    dl->AddRectFilled(p, ImVec2(p.x + sz.x, p.y + sz.y), IM_COL32(32, 34, 40, 255), 4.0f);
                    if (e.type == AssetType::Texture) {
                        Texture* tex = AssetManager::Get().GetTexture(e.ref);
                        if (tex && tex->Id()) {
                            float w = (float)std::max(1, tex->Width()), h = (float)std::max(1, tex->Height());
                            float s = std::min(sz.x / w, sz.y / h);
                            ImVec2 isz(w * s, h * s), o(p.x + (sz.x - isz.x) * 0.5f, p.y + (sz.y - isz.y) * 0.5f);
                            dl->AddImage((ImTextureID)(intptr_t)tex->Id(), o, ImVec2(o.x + isz.x, o.y + isz.y));
                        }
                    } else {
                        const char* tn = AssetTypeName(e.type);
                        ImVec2 ts = ImGui::CalcTextSize(tn);
                        dl->AddRectFilled(p, ImVec2(p.x + sz.x, p.y + 6), TypeColor(e.type), 4.0f);
                        dl->AddText(ImVec2(p.x + (sz.x - ts.x) * 0.5f, p.y + (sz.y - ts.y) * 0.5f), TypeColor(e.type), tn);
                    }
                    if (sel) dl->AddRect(p, ImVec2(p.x + sz.x, p.y + sz.y), IM_COL32(255, 200, 60, 255), 4.0f, 0, 2.0f);
                    if (e.favorite) dl->AddText(ImVec2(p.x + 3, p.y + 6), IM_COL32(255, 210, 60, 255), "*");
                    std::string nm = e.name;
                    while (nm.size() > 3 && ImGui::CalcTextSize(nm.c_str()).x > sz.x) nm.pop_back();
                    ImGui::TextUnformatted(nm.c_str());
                    ImGui::EndGroup();
                } else {
                    std::string label = std::string(e.favorite ? "* " : "  ") + e.name;
                    clicked = ImGui::Selectable(label.c_str(), sel, ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_SpanAllColumns);
                    activated = clicked && ImGui::IsMouseDoubleClicked(0);
                    ImGui::SameLine(ImGui::GetContentRegionAvail().x * 0.55f);
                    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(TypeColor(e.type)), "%s", AssetTypeName(e.type));
                    ImGui::SameLine(ImGui::GetContentRegionAvail().x * 0.8f);
                    ImGui::TextDisabled("%s", HumanSize(e.size).c_str());
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", e.ref.c_str());
                if (ImGui::BeginDragDropSource()) {
                    ImGui::SetDragDropPayload("STRATA_ASSET", e.ref.c_str(), e.ref.size() + 1);
                    ImGui::Text("%s", e.ref.c_str());
                    ImGui::EndDragDropSource();
                }
                if (clicked) select(e.ref);
                if (activated) openAsset(e);
                if (ImGui::BeginPopupContextItem("##ctx")) {
                    select(e.ref);
                    if (ImGui::MenuItem("Open")) openAsset(e);
                    if (ImGui::MenuItem(e.favorite ? "Remove Favorite" : "Add Favorite")) { S.meta.favorite = !e.favorite; saveMeta(); }
                    if (ImGui::MenuItem("Show In Project Browser")) {
                        auto sl = e.ref.find_last_of('/');
                        m_browserDir = sl == std::string::npos ? "Assets" : e.ref.substr(0, sl);
                        showBrowser = true;
                    }
                    if (ImGui::MenuItem("Copy Path")) ImGui::SetClipboardText(e.ref.c_str());
                    ImGui::Separator();
                    if (ImGui::MenuItem("Delete...")) S.deleteTarget = e.ref;
                    ImGui::EndPopup();
                }
                ImGui::PopID();
                if (S.grid && ++col < perRow) ImGui::SameLine(); else col = 0;
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Reports")) {
            struct R { const char* n; int k; };
            for (R r : {R{"Validate", 1}, R{"Duplicates", 2}, R{"Missing", 3}, R{"Unused", 4}, R{"Needs Reimport", 5}}) {
                if (ImGui::Button(r.n)) {
                    S.reportKind = r.k; S.issues.clear(); S.dupes.clear(); S.list.clear();
                    if (r.k == 1) S.issues = S.db.Validate();
                    else if (r.k == 2) S.dupes = S.db.FindDuplicates();
                    else if (r.k == 3) S.issues = S.db.FindMissing();
                    else if (r.k == 4) S.list = S.db.FindUnused();
                    else S.list = S.db.NeedsReimport();
                }
                ImGui::SameLine();
            }
            ImGui::NewLine();
            ImGui::Separator();
            ImGui::BeginChild("##areport", ImVec2(0, 0), false);
            if (S.reportKind == 0) ImGui::TextDisabled("Run a report.");
            else if (S.reportKind == 2) {
                if (S.dupes.empty()) ImGui::TextDisabled("No duplicate assets.");
                for (size_t g = 0; g < S.dupes.size(); ++g) {
                    ImGui::Text("Group %d (%d identical files)", (int)g + 1, (int)S.dupes[g].size());
                    for (const auto& r : S.dupes[g]) if (ImGui::Selectable(("  " + r + "##d" + std::to_string(g)).c_str(), S.selected == r)) select(r);
                }
            } else if (S.reportKind == 1 || S.reportKind == 3) {
                if (S.issues.empty()) ImGui::TextDisabled("No problems found.");
                for (size_t i = 0; i < S.issues.size(); ++i) {
                    const AssetIssue& is = S.issues[i];
                    ImGui::TextColored(is.error ? ImVec4(1, 0.4f, 0.4f, 1) : ImVec4(1, 0.8f, 0.3f, 1), "%s", is.error ? "[error]" : "[warn]");
                    ImGui::SameLine();
                    if (ImGui::Selectable((is.ref + " - " + is.message + "##i" + std::to_string(i)).c_str(), S.selected == is.ref)) select(is.ref);
                }
            } else {
                if (S.list.empty()) ImGui::TextDisabled("Nothing to report.");
                for (const auto& r : S.list) if (ImGui::Selectable(r.c_str(), S.selected == r)) select(r);
                if (S.reportKind == 5 && !S.list.empty() && ImGui::Button("Reimport All")) {
                    for (const auto& r : S.list) S.db.MarkImported(r);
                    S.list.clear(); S.dirty = true;
                }
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::EndChild();
    ImGui::SameLine();

    // ---- Right: inspector / preview
    ImGui::BeginChild("##ainspect", ImVec2(0, 0), true);
    const AssetEntry* cur = S.selected.empty() ? nullptr : S.db.Find(S.selected);
    if (!cur) ImGui::TextDisabled("Select an asset.");
    else {
        if (!S.metaLoaded) select(cur->ref);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(TypeColor(cur->type)), "%s", AssetTypeName(cur->type));
        ImGui::SameLine(); ImGui::TextUnformatted(cur->name.c_str());
        ImGui::TextDisabled("%s  -  %s", cur->ref.c_str(), HumanSize(cur->size).c_str());
        if (cur->type == AssetType::Texture) {
            Texture* tex = AssetManager::Get().GetTexture(cur->ref);
            if (tex && tex->Id()) {
                float w = (float)std::max(1, tex->Width()), h = (float)std::max(1, tex->Height());
                float s = std::min(ImGui::GetContentRegionAvail().x / w, 200.0f / h);
                ImGui::Image((ImTextureID)(intptr_t)tex->Id(), ImVec2(w * s, h * s));
                ImGui::TextDisabled("%d x %d", tex->Width(), tex->Height());
            }
        }
        bool fav = S.meta.favorite;
        if (ImGui::Checkbox("Favorite", &fav)) { S.meta.favorite = fav; saveMeta(); }
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextMultiline("##notes", &S.meta.notes, ImVec2(-1, 48))) { SaveMeta(project.root / cur->ref, S.meta); }
        ImGui::TextDisabled("Tags");
        for (size_t i = 0; i < S.meta.tags.size(); ++i) {
            if (ImGui::SmallButton((S.meta.tags[i] + " x##tag" + std::to_string(i)).c_str())) { S.meta.tags.erase(S.meta.tags.begin() + i); saveMeta(); break; }
            ImGui::SameLine();
        }
        ImGui::NewLine();
        ImGui::SetNextItemWidth(-60);
        bool addTag = ImGui::InputTextWithHint("##tagin", "new tag", &S.tagInput, ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if ((ImGui::Button("Add") || addTag) && !S.tagInput.empty()) {
            if (std::find(S.meta.tags.begin(), S.meta.tags.end(), S.tagInput) == S.meta.tags.end()) S.meta.tags.push_back(S.tagInput);
            S.tagInput.clear(); saveMeta();
        }
        ImGui::Separator();

        // Import settings (per type) + reimport
        ImportSettings& im = S.meta.import;
        const bool changed = S.db.NeedsReimport().end() != std::find(S.db.NeedsReimport().begin(), S.db.NeedsReimport().end(), cur->ref);
        bool hasSettings = true;
        switch (cur->type) {
            case AssetType::Model:
                ImGui::TextDisabled("Model import");
                ImGui::DragFloat("Scale", &im.scale, 0.01f, 0.001f, 1000.0f);
                ImGui::Checkbox("Flip UV", &im.flipUV);
                ImGui::Checkbox("Generate normals", &im.generateNormals);
                ImGui::Checkbox("Merge meshes", &im.mergeMeshes);
                break;
            case AssetType::Texture:
                ImGui::TextDisabled("Texture import");
                ImGui::Checkbox("Generate mipmaps", &im.generateMips);
                ImGui::Checkbox("sRGB", &im.srgb);
                ImGui::Checkbox("Pixel art (nearest)", &im.pixelArt);
                ImGui::InputInt("Max size (0 = none)", &im.maxSize);
                break;
            case AssetType::Audio:
                ImGui::TextDisabled("Audio import");
                ImGui::Checkbox("Streaming", &im.streaming);
                ImGui::Checkbox("Force mono", &im.forceMono);
                break;
            case AssetType::Font:
                ImGui::TextDisabled("Font import");
                ImGui::InputInt("Font size", &im.fontSize);
                break;
            default: hasSettings = false; break;
        }
        if (hasSettings) {
            if (changed) ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "Changed since last import");
            if (ImGui::Button(changed ? "Reimport" : "Apply Settings")) {
                S.db.MarkImported(cur->ref, &im);
                S.meta = LoadMeta(project.root / cur->ref);
                AssetManager::Get().GetTexture(cur->ref);
                STRATA_INFO("Reimported {}", cur->ref);
            }
        }

        // Model details
        if (cur->type == AssetType::Model) {
            ImGui::Separator();
            if (!S.model.ok) ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s", S.model.error.c_str());
            else {
                ImGui::Text("%s: %d meshes, %d primitives", S.model.format.c_str(), S.model.meshes, S.model.primitives);
                ImGui::Text("%d verts, %d tris", S.model.vertices, S.model.triangles);
                ImGui::Text("%d materials, %d textures", S.model.materials, S.model.textures);
                ImGui::Text("%d skins, %d joints, %d animations", S.model.skins, S.model.joints, S.model.animations);
                ImGui::Text("Bounds %.2f %.2f %.2f -> %.2f %.2f %.2f", S.model.boundsMin.x, S.model.boundsMin.y, S.model.boundsMin.z,
                            S.model.boundsMax.x, S.model.boundsMax.y, S.model.boundsMax.z);
                for (const auto& m : S.model.materialNames) ImGui::BulletText("Material: %s", m.c_str());
                for (const auto& t : S.model.textureRefs) ImGui::BulletText("Texture: %s", t.c_str());
                for (size_t i = 0; i < S.model.animationNames.size(); ++i)
                    ImGui::BulletText("Anim: %s (%.2fs)", S.model.animationNames[i].c_str(), i < S.model.animationDurations.size() ? S.model.animationDurations[i] : 0.0f);
            }
        }

        // Dependencies
        auto deps = S.db.DependenciesOf(cur->ref);
        auto users = S.db.DependentsOf(cur->ref);
        ImGui::Separator();
        if (ImGui::TreeNode("Dependencies", "Dependencies (%d)", (int)deps.size())) {
            for (const auto& d : deps) {
                bool missing = !fs::Exists(project.root / d);
                if (missing) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.4f, 0.4f, 1));
                if (ImGui::Selectable((d + (missing ? " (missing)" : "") + "##dep").c_str())) { if (!missing) select(d); }
                if (missing) ImGui::PopStyleColor();
            }
            ImGui::TreePop();
        }
        if (ImGui::TreeNode("Used By", "Used By (%d)", (int)users.size())) {
            for (const auto& u : users) if (ImGui::Selectable((u + "##use").c_str())) select(u);
            ImGui::TreePop();
        }
    }
    ImGui::EndChild();

    // ---- Delete confirmation
    if (!S.deleteTarget.empty()) { ImGui::OpenPopup("Delete Asset"); }
    if (ImGui::BeginPopupModal("Delete Asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        auto users = S.db.DependentsOf(S.deleteTarget);
        ImGui::Text("Delete %s?", S.deleteTarget.c_str());
        if (!users.empty()) ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "Referenced by %d other asset(s).", (int)users.size());
        if (ImGui::Button("Delete")) {
            fs::Path abs = project.root / S.deleteTarget;
            std::error_code ec;
            std::filesystem::remove(abs, ec);
            std::filesystem::remove(MetaPathFor(abs), ec);
            if (ec) STRATA_ERROR("Delete failed: {}", S.deleteTarget);
            if (S.selected == S.deleteTarget) { S.selected.clear(); S.metaLoaded = false; }
            S.deleteTarget.clear(); S.dirty = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) { S.deleteTarget.clear(); ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
    ImGui::End();
}

} // namespace strata
