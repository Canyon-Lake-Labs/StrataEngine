// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Inspector: editable transform and component properties for the primary selection.
#include "Editor/EditorApp.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>

namespace strata {

namespace {

bool DragVec3(const char* label, Vec3& v, float speed = 0.05f, float mn = 0.0f, float mx = 0.0f) {
    return ImGui::DragFloat3(label, &v.x, speed, mn, mx, "%.3f");
}

bool ColorVec3(const char* label, Vec3& v) { return ImGui::ColorEdit3(label, &v.x); }

// Text field with a dropdown listing project assets of the given kind.
bool AssetField(EditorApp& app, const char* label, std::string& ref, AssetKind kind,
                const std::vector<std::string>& extras = {}) {
    bool changed = false;
    ImGui::PushID(label);
    float bw = 28.0f;
    ImGui::SetNextItemWidth(ImGui::CalcItemWidth() - bw - ImGui::GetStyle().ItemSpacing.x);
    changed |= ImGui::InputText("##ref", &ref);
    ImGui::SameLine();
    if (ImGui::Button("...", ImVec2(bw, 0))) ImGui::OpenPopup("pick");
    ImGui::SameLine();
    ImGui::TextUnformatted(label);
    if (ImGui::BeginPopup("pick")) {
        if (ImGui::Selectable("(none)")) { ref.clear(); changed = true; }
        for (auto& e : extras)
            if (ImGui::Selectable(e.c_str())) { ref = e; changed = true; }
        if (app.inProject) {
            for (auto& de : fs::ListDirectory(app.project.AssetsDir(), true)) {
                if (de.isDirectory || ClassifyAsset(de.path) != kind) continue;
                std::string rel = AssetManager::Get().MakeRelative(de.path);
                if (ImGui::Selectable(rel.c_str())) { ref = rel; changed = true; }
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
    return changed;
}

bool LayerMask(const char* label, uint32_t& mask) {
    bool changed = false;
    ImGui::PushID(label);
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%08X", mask);
    if (ImGui::Button(buf)) ImGui::OpenPopup("mask");
    ImGui::SameLine();
    ImGui::TextUnformatted(label);
    if (ImGui::BeginPopup("mask")) {
        if (ImGui::Button("All")) { mask = 0xFFFFFFFFu; changed = true; }
        ImGui::SameLine();
        if (ImGui::Button("None")) { mask = 0; changed = true; }
        for (int i = 0; i < 32; ++i) {
            bool b = (mask >> i) & 1u;
            std::snprintf(buf, sizeof buf, "%d", i);
            if (ImGui::Checkbox(buf, &b)) { mask = b ? (mask | (1u << i)) : (mask & ~(1u << i)); changed = true; }
            if ((i % 8) != 7) ImGui::SameLine();
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
    return changed;
}

} // namespace

void EditorApp::DrawInspector() {
    if (!showInspector) return;
    if (!ImGui::Begin("Inspector", &showInspector)) { ImGui::End(); return; }
    GameObject* o = scene.PrimarySelection();
    if (!o) {
        ImGui::TextDisabled(scene.Selection().empty() ? "Nothing selected." : "Selection not found.");
        ImGui::End();
        return;
    }
    bool ed = false;
    ImGui::Checkbox("##active", &o->active); ed |= ImGui::IsItemDeactivatedAfterEdit();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ed |= ImGui::InputText("##name", &o->name);
    ed |= ImGui::Checkbox("Visible", &o->visible);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(90);
    ed |= ImGui::SliderInt("Layer", &o->layer, 0, 31);
    ImGui::TextDisabled("id %016llx", (unsigned long long)o->id.Value());
    if (ImGui::IsItemClicked()) ed = false;

    ImGui::Separator();
    if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
        Transform& t = o->transform;
        ed |= DragVec3("Position", t.position);
        ed |= DragVec3("Rotation", t.euler, 0.5f);
        ed |= DragVec3("Scale", t.scale, 0.02f);
        if (t.parent) ImGui::TextDisabled("Parent: %s", t.parent->name.c_str());
    }

    Component* remove = nullptr;
    for (auto& cp : o->components) {
        Component* c = cp.get();
        bool keep = true;
        ImGui::PushID(c);
        std::string hdr = std::string(c->TypeName());
        if (ImGui::CollapsingHeader(hdr.c_str(), &keep, ImGuiTreeNodeFlags_DefaultOpen)) {
            ed |= ImGui::Checkbox("Enabled", &c->enabled);
            switch (c->Type()) {
            case ComponentType::MeshRenderer: {
                auto* m = static_cast<MeshRenderer*>(c);
                ed |= AssetField(*this, "Mesh", m->meshPath, AssetKind::Mesh,
                                 {"builtin:cube", "builtin:sphere", "builtin:cylinder", "builtin:plane"});
                ed |= ColorVec3("Albedo", m->material.albedo);
                ed |= ColorVec3("Emissive", m->material.emissive);
                ed |= ImGui::SliderFloat("Specular", &m->material.specular, 0, 1);
                ed |= ImGui::SliderFloat("Shininess", &m->material.shininess, 1, 256);
                ed |= ImGui::DragFloat("UV Scale", &m->material.uvScale, 0.05f, 0.01f, 100.0f);
                ed |= AssetField(*this, "Texture", m->material.texturePath, AssetKind::Texture, {"checker"});
                ed |= ImGui::Checkbox("Cast Shadows", &m->castShadows);
                ed |= ImGui::Checkbox("Receive Shadows", &m->receiveShadows);
                break;
            }
            case ComponentType::Camera: {
                auto* k = static_cast<CameraComponent*>(c);
                ed |= ImGui::Checkbox("Primary", &k->primary);
                ed |= ImGui::Checkbox("Orthographic", &k->orthographic);
                if (k->orthographic) ed |= ImGui::DragFloat("Ortho Size", &k->orthoSize, 0.1f, 0.1f, 200.0f);
                else ed |= ImGui::SliderFloat("FOV", &k->fovDeg, 10, 140);
                ed |= ImGui::DragFloat("Near", &k->nearZ, 0.01f, 0.01f, 10.0f);
                ed |= ImGui::DragFloat("Far", &k->farZ, 1.0f, 1.0f, 5000.0f);
                break;
            }
            case ComponentType::Light: {
                auto* l = static_cast<LightComponent*>(c);
                int lt = (int)l->lightType;
                if (ImGui::Combo("Type", &lt, "Directional\0Point\0Spot\0")) { l->lightType = (LightType)lt; ed = true; }
                ed |= ColorVec3("Color", l->color);
                ed |= ImGui::DragFloat("Intensity", &l->intensity, 0.02f, 0.0f, 50.0f);
                if (l->lightType != LightType::Directional) ed |= ImGui::DragFloat("Range", &l->range, 0.1f, 0.1f, 500.0f);
                if (l->lightType == LightType::Spot) ed |= ImGui::SliderFloat("Spot Angle", &l->spotAngleDeg, 5, 120);
                ed |= ImGui::Checkbox("Cast Shadows", &l->castShadows);
                break;
            }
            case ComponentType::Rigidbody: {
                auto* r = static_cast<Rigidbody*>(c);
                ed |= ImGui::Checkbox("Static", &r->isStatic);
                ed |= ImGui::Checkbox("Use Gravity", &r->useGravity);
                ed |= ImGui::DragFloat("Mass", &r->mass, 0.05f, 0.01f, 10000.0f);
                ed |= ImGui::SliderFloat("Drag", &r->drag, 0, 5);
                ed |= ImGui::SliderFloat("Restitution", &r->restitution, 0, 1);
                ed |= ImGui::SliderFloat("Friction", &r->friction, 0, 2);
                ed |= LayerMask("Collision Mask", r->collisionMask);
                break;
            }
            case ComponentType::BoxCollider: {
                auto* b = static_cast<BoxCollider*>(c);
                ed |= DragVec3("Center", b->center);
                ed |= DragVec3("Size", b->size, 0.05f, 0.01f, 1000.0f);
                ed |= ImGui::Checkbox("Trigger", &b->isTrigger);
                break;
            }
            case ComponentType::SphereCollider: {
                auto* s = static_cast<SphereCollider*>(c);
                ed |= DragVec3("Center", s->center);
                ed |= ImGui::DragFloat("Radius", &s->radius, 0.02f, 0.01f, 500.0f);
                ed |= ImGui::Checkbox("Trigger", &s->isTrigger);
                break;
            }
            case ComponentType::AudioSource: {
                auto* a = static_cast<AudioSource*>(c);
                ed |= AssetField(*this, "Clip", a->clipPath, AssetKind::Audio);
                ed |= ImGui::SliderFloat("Volume", &a->volume, 0, 2);
                ed |= ImGui::SliderFloat("Pitch", &a->pitch, 0.25f, 3);
                ed |= ImGui::Checkbox("Loop", &a->loop);
                ed |= ImGui::Checkbox("Play On Awake", &a->playOnAwake);
                ed |= ImGui::Checkbox("Spatial", &a->spatial);
                if (a->spatial) {
                    ed |= ImGui::DragFloat("Min Distance", &a->minDistance, 0.1f, 0.01f, 500.0f);
                    ed |= ImGui::DragFloat("Max Distance", &a->maxDistance, 0.1f, 0.1f, 2000.0f);
                }
                break;
            }
            case ComponentType::Script: {
                auto* s = static_cast<ScriptComponent*>(c);
                ed |= AssetField(*this, "Script", s->scriptPath, AssetKind::Script);
                if (s->failed) ImGui::TextColored(ImVec4(1, 0.35f, 0.3f, 1), "Error: %s", s->lastError.c_str());
                break;
            }
            }
        }
        ImGui::PopID();
        if (!keep) remove = c;
    }
    if (remove && play == PlayState::Edit) { o->Remove(remove); ed = true; }

    ImGui::Separator();
    if (ImGui::Button("Add Component", ImVec2(-1, 0))) ImGui::OpenPopup("addcomp");
    if (ImGui::BeginPopup("addcomp")) {
        for (int i = 0; i < 8; ++i) {
            auto t = (ComponentType)i;
            if (ImGui::MenuItem(ComponentTypeName(t), nullptr, false, !o->Get(t))) { o->Add(t); ed = true; }
        }
        ImGui::EndPopup();
    }
    if (ed) MarkEdited();
    ImGui::End();
}

} // namespace strata
