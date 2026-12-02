// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Inspector: editable transform and component properties for the primary selection.
#include "Editor/EditorApp.h"
#include "Assets/WeaponAsset.h"
#include "Core/Log.h"
#include "Editor/ComponentTools.h"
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

bool VisgroupField(std::vector<std::string>& groups) {
    std::string text;
    for (size_t i = 0; i < groups.size(); ++i) {
        if (i) text += ", ";
        text += groups[i];
    }
    bool changed = ImGui::InputText("VisGroups", &text);
    if (changed) {
        groups.clear();
        std::string part;
        for (char c : text) {
            if (c == ',') {
                size_t a = part.find_first_not_of(" \t");
                size_t b = part.find_last_not_of(" \t");
                if (a != std::string::npos) groups.push_back(part.substr(a, b - a + 1));
                part.clear();
            } else part += c;
        }
        size_t a = part.find_first_not_of(" \t");
        size_t b = part.find_last_not_of(" \t");
        if (a != std::string::npos) groups.push_back(part.substr(a, b - a + 1));
    }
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
    ed |= VisgroupField(o->visgroups);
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

    static Json componentClipboard;   // last copied component (editor-wide)
    Component* remove = nullptr;
    Component* reset = nullptr;
    auto issues = ValidateComponents(*o);
    for (auto& cp : o->components) {
        Component* c = cp.get();
        bool keep = true;
        ImGui::PushID(c);
        std::string hdr = std::string(c->TypeName());
        const bool open = ImGui::CollapsingHeader(hdr.c_str(), &keep, ImGuiTreeNodeFlags_DefaultOpen);
        if (ImGui::BeginPopupContextItem("compctx")) {
            if (ImGui::MenuItem("Copy Component")) componentClipboard = CopyComponent(*c);
            const bool match = componentClipboard.is_object() && componentClipboard.value("type", "") == std::string(c->TypeName());
            if (ImGui::MenuItem("Paste Values", nullptr, false, match && play == PlayState::Edit)) { PasteComponent(*o, componentClipboard); ed = true; }
            if (ImGui::MenuItem("Reset", nullptr, false, play == PlayState::Edit)) reset = c;
            if (ImGui::MenuItem("Remove", nullptr, false, play == PlayState::Edit)) keep = false;
            ImGui::EndPopup();
        }
        if (open) {
            for (const auto& is : issues)
                if (is.type == c->Type())
                    ImGui::TextColored(is.error ? ImVec4(1, .4f, .4f, 1) : ImVec4(1, .8f, .3f, 1), "%s %s", is.error ? "Error:" : "Warning:", is.message.c_str());
            ed |= ImGui::Checkbox("Enabled", &c->enabled);
            switch (c->Type()) {
            case ComponentType::MeshRenderer: {
                auto* m = static_cast<MeshRenderer*>(c);
                ed |= AssetField(*this, "Mesh", m->meshPath, AssetKind::Mesh,
                                 {"builtin:cube", "builtin:sphere", "builtin:cylinder", "builtin:plane"});
                ed |= ColorVec3("Albedo", m->material.albedo);
                ed |= ColorVec3("Emissive", m->material.emissive);
                ed |= ImGui::SliderFloat("Metallic", &m->material.metallic, 0, 1);
                ed |= ImGui::SliderFloat("Roughness", &m->material.roughness, 0, 1);
                ed |= ImGui::SliderFloat("Shininess (legacy)", &m->material.shininess, 1, 256);
                ed |= ImGui::DragFloat("UV Scale", &m->material.uvScale, 0.05f, 0.01f, 100.0f);
                ed |= AssetField(*this, "Texture", m->material.texturePath, AssetKind::Texture, {"checker"});
                ed |= ImGui::Checkbox("Cast Shadows", &m->castShadows);
                ed |= ImGui::Checkbox("Receive Shadows", &m->receiveShadows);
                ed |= ImGui::Checkbox("Double Sided", &m->doubleSided);
                if (!hideTooltips && ImGui::IsItemHovered()) ImGui::SetTooltip("Disable backface culling for this object (lit and shadow draws).");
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
                ed |= ImGui::DragFloat("Angular Drag", &r->angularDrag, 0.01f, 0, 10);
                ed |= ImGui::Checkbox("Lock Rotation", &r->lockRotation);
                ed |= DragVec3("Angular Velocity", r->angularVelocity, 0.5f);
                ImGui::TextDisabled("Angular velocity is degrees/sec (tilt/roll/yaw).");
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
                if (!s->scriptPath.empty()) {
                    if (ImGui::Button("Edit Script")) OpenScriptEditor(AssetManager::Get().Resolve(s->scriptPath));
                    ImGui::SameLine();
                    ImGui::TextDisabled("Lua or GDScript (.gd)");
                }
                if (s->failed) ImGui::TextColored(ImVec4(1, 0.35f, 0.3f, 1), "Error: %s", s->lastError.c_str());
                break;
            }
            case ComponentType::Weapon: {
                auto* w = static_cast<WeaponComponent*>(c);
                ed |= ImGui::InputText("Weapon Asset", &w->weaponAssetPath);
                if (!hideTooltips && ImGui::IsItemHovered()) ImGui::SetTooltip("Project-relative .strweapon. Stats come from this asset; the values below are the cached fallback.");
                if (ImGui::Button("Reload From Asset")) {
                    std::string werr;
                    if (w->weaponAssetPath.empty()) STRATA_WARN("Weapon has no asset path to reload");
                    else if (ResolveWeaponAsset(*w, &werr)) { ed = true; STRATA_INFO("Reloaded weapon from '{}'", w->weaponAssetPath); }
                }
                ImGui::SameLine();
                if (ImGui::Button("Save To Asset") && !w->weaponAssetPath.empty()) {
                    std::string werr;
                    if (SaveWeaponAsset(AssetManager::Get().Resolve(w->weaponAssetPath), *w, &werr))
                        STRATA_INFO("Saved weapon asset '{}'", w->weaponAssetPath);
                    else STRATA_ERROR("Save weapon asset failed: {}", werr);
                }
                ed |= ImGui::InputText("Name", &w->printName);
                int kind = (int)w->kind;
                if (ImGui::Combo("Behavior", &kind, "Hitscan\0Projectile\0Physics Gun\0Melee\0")) {
                    w->kind = (WeaponKind)kind;
                    ed = true;
                }
                ed |= ImGui::DragInt("Slot", &w->slot, 0.1f, 0, 9);
                ed |= ImGui::Checkbox("Automatic", &w->automatic);
                ed |= ImGui::DragFloat("Cycle Time", &w->cycleTime, 0.005f, 0.01f, 5.0f, "%.3f s");
                ed |= ImGui::DragFloat("Damage", &w->damage, 0.5f, 0.0f, 10000.0f);
                ed |= ImGui::DragFloat("Range", &w->range, 1.0f, 0.1f, 5000.0f);
                ed |= ImGui::DragFloat("Spread", &w->spreadDeg, 0.01f, 0.0f, 45.0f, "%.2f deg");
                ed |= ImGui::DragInt("Pellets", &w->pellets, 0.1f, 1, 64);
                if (w->kind == WeaponKind::Projectile) {
                    ed |= ImGui::DragFloat("Projectile Speed", &w->projectileSpeed, 0.5f, 0.1f, 500.0f);
                    ed |= ImGui::DragFloat("Projectile Radius", &w->projectileRadius, 0.01f, 0.01f, 5.0f);
                    ed |= ImGui::DragFloat("Projectile Gravity", &w->projectileGravity, 0.05f, 0.0f, 5.0f);
                }
                ed |= ImGui::DragFloat("Impulse", &w->impulse, 0.25f, 0.0f, 500.0f);
                ed |= ImGui::DragInt("Clip Size", &w->clipSize, 0.2f, 1, 999);
                ed |= ImGui::DragInt("Reserve Ammo", &w->reserveAmmo, 1.0f, 0, 99999);
                ed |= ImGui::Checkbox("Infinite Ammo", &w->infiniteAmmo);
                ed |= ImGui::DragFloat("Reload Time", &w->reloadTime, 0.05f, 0.0f, 20.0f);
                ed |= ImGui::DragFloat("Recoil", &w->recoil, 0.05f, 0.0f, 20.0f);
                if (ImGui::CollapsingHeader("Viewmodel")) {
                    ed |= AssetField(*this, "Viewmodel", w->viewModelPath, AssetKind::Mesh,
                                     {"builtin:viewmodel_rifle", "builtin:viewmodel_physgun", "builtin:viewmodel_shotgun"});
                    ed |= AssetField(*this, "World Model", w->worldModelPath, AssetKind::Mesh,
                                     {"builtin:cube", "builtin:cylinder"});
                    ed |= DragVec3("VM Offset", w->viewModelOffset, 0.005f);
                    ed |= DragVec3("VM Rotation", w->viewModelRotation, 0.5f);
                    ed |= DragVec3("VM Scale", w->viewModelScale, 0.005f);
                    ed |= ImGui::SliderFloat("VM FOV", &w->viewModelFov, 20, 90);
                }
                if (ImGui::CollapsingHeader("Modular Fire Animation")) {
                    ed |= ImGui::Checkbox("Prebuilt Raise", &w->usePrebuiltFire);
                    ed |= ImGui::Checkbox("Return To Normal", &w->returnToNormal);
                    ed |= ImGui::DragFloat("Animation Speed", &w->animationSpeed, 0.01f, 0.05f, 10.0f);
                    ed |= ImGui::DragFloat("Return Speed", &w->returnSpeed, 0.01f, 0.05f, 10.0f);
                    ed |= ImGui::DragFloat("Return Duration", &w->returnDuration, 0.005f, 0.01f, 5.0f);
                    if (w->usePrebuiltFire) {
                        ed |= ImGui::DragFloat("Raise Distance", &w->prebuiltRaise, 0.01f, 0.0f, 2.0f);
                        ed |= ImGui::DragFloat("Raise Duration", &w->prebuiltDuration, 0.005f, 0.01f, 5.0f);
                    } else {
                        ImGui::TextDisabled("Named parts, interpolated in order. near = early advance.");
                        int removeStage = -1;
                        for (int si = 0; si < (int)w->fireStages.size(); ++si) {
                            auto& s = w->fireStages[(size_t)si];
                            ImGui::PushID(si);
                            bool open = ImGui::CollapsingHeader(s.name.c_str(), ImGuiTreeNodeFlags_DefaultOpen);
                            if (open) {
                                ed |= ImGui::InputText("Name", &s.name);
                                ed |= DragVec3("Add Offset", s.offset, 0.005f);
                                ed |= DragVec3("Add Rotation", s.rotation, 0.5f);
                                ed |= DragVec3("Scale", s.scale, 0.005f);
                                ed |= ImGui::DragFloat("Duration", &s.duration, 0.005f, 0.01f, 5.0f);
                                ed |= ImGui::SliderFloat("Near", &s.nearT, 0.5f, 1.0f);
                                if (ImGui::Button("Remove Part")) removeStage = si;
                            }
                            ImGui::PopID();
                        }
                        if (removeStage >= 0) {
                            w->fireStages.erase(w->fireStages.begin() + removeStage);
                            ed = true;
                        }
                        if (ImGui::Button("Add Animation Part")) {
                            ViewmodelStage s;
                            s.name = "animation" + std::to_string(w->fireStages.size() + 1);
                            w->fireStages.push_back(s);
                            ed = true;
                        }
                    }
                }
                if (ImGui::CollapsingHeader("Physics Gun / Alt Fire")) {
                    ed |= ImGui::DragFloat("Grab Distance", &w->grabDistance, 0.1f, 0.5f, 100.0f);
                    ed |= ImGui::DragFloat("Grab Force", &w->grabForce, 5.0f, 0.0f, 10000.0f);
                    ed |= ImGui::DragFloat("Grab Damping", &w->grabDamping, 0.1f, 0.0f, 200.0f);
                    ed |= ImGui::DragFloat("Grab Torque", &w->grabTorque, 0.5f, 0.0f, 2000.0f);
                    ed |= ImGui::DragFloat("Throw Impulse", &w->throwImpulse, 0.25f, 0.0f, 500.0f);
                    ed |= ImGui::Checkbox("Grab While Holding", &w->grabWhileHolding);
                    ed |= ColorVec3("Beam Color", w->beamColor);
                }
                break;
            }
            case ComponentType::Menu: {
                auto* m = static_cast<MenuComponent*>(c);
                ed |= ImGui::Checkbox("Strata Default Menu", &m->useDefault);
                ed |= ImGui::Checkbox("Open On Start", &m->startOpen);
                ed |= ImGui::InputText("Title", &m->title);
                ed |= ImGui::InputText("Subtitle", &m->subtitle);
                ed |= AssetField(*this, "Menu Script", m->customScriptPath, AssetKind::Script);
                ImGui::TextDisabled("Use the Script Editor for custom action code.");
                if (!m->useDefault) {
                    int remove = -1;
                    for (int bi = 0; bi < (int)m->buttons.size(); ++bi) {
                        auto& b = m->buttons[(size_t)bi];
                        ImGui::PushID(bi);
                        if (ImGui::CollapsingHeader(("Button " + std::to_string(bi + 1)).c_str())) {
                            ed |= ImGui::InputText("Label", &b.label);
                            ed |= ImGui::InputText("Action", &b.action);
                            ed |= ImGui::InputText("Argument", &b.argument);
                            ImGui::TextDisabled("resume, quit, restart, load_scene, run_script");
                            if (ImGui::Button("Remove Button")) remove = bi;
                        }
                        ImGui::PopID();
                    }
                    if (remove >= 0) { m->buttons.erase(m->buttons.begin() + remove); ed = true; }
                    if (ImGui::Button("Add Menu Button")) {
                        MenuButton b;
                        b.label = "New Button";
                        b.action = "resume";
                        m->buttons.push_back(b);
                        ed = true;
                    }
                }
                if (ImGui::CollapsingHeader("Chapters")) {
                    int removeChapter = -1;
                    for (int ci = 0; ci < (int)m->chapters.size(); ++ci) {
                        auto& ch = m->chapters[(size_t)ci];
                        ImGui::PushID(1000 + ci);
                        if (ImGui::CollapsingHeader(("Chapter " + std::to_string(ci + 1)).c_str())) {
                            ed |= ImGui::InputText("Title", &ch.label);
                            ed |= ImGui::InputText("Action", &ch.action);
                            ed |= ImGui::InputText("Scene", &ch.argument);
                            if (ImGui::Button("Remove Chapter")) removeChapter = ci;
                        }
                        ImGui::PopID();
                    }
                    if (removeChapter >= 0) { m->chapters.erase(m->chapters.begin() + removeChapter); ed = true; }
                    if (ImGui::Button("Add Chapter")) {
                        MenuButton b;
                        b.label = "Chapter " + std::to_string(m->chapters.size() + 1);
                        b.action = "load_scene";
                        m->chapters.push_back(b);
                        ed = true;
                    }
                }
                break;
            }
            case ComponentType::EntityIO: {
                auto* io = static_cast<EntityIOComponent*>(c);
                ed |= ImGui::InputText("Target Name", &io->targetName);
                ed |= ImGui::Checkbox("Trigger On Touch", &io->trigger);
                ed |= ImGui::Checkbox("Fire Once", &io->fireOnce);
                ed |= ImGui::Checkbox("Interactable (E to use)", &io->interactable);
                if (io->interactable) ed |= ImGui::DragFloat("Use Range", &io->useRange, 0.05f, 0.5f, 50.0f);
                int remove = -1;
                for (int oi = 0; oi < (int)io->outputs.size(); ++oi) {
                    auto& out = io->outputs[(size_t)oi];
                    ImGui::PushID(oi);
                    if (ImGui::CollapsingHeader(("Output " + std::to_string(oi + 1)).c_str())) {
                        ed |= ImGui::InputText("Event", &out.event);
                        ed |= ImGui::InputText("Target", &out.target);
                        ed |= ImGui::InputText("Input", &out.input);
                        ed |= ImGui::InputText("Parameter", &out.parameter);
                        ed |= ImGui::DragFloat("Delay", &out.delay, 0.01f, 0.0f, 30.0f);
                        ed |= ImGui::Checkbox("Once", &out.once);
                        if (ImGui::Button("Remove Output")) remove = oi;
                    }
                    ImGui::PopID();
                }
                if (remove >= 0) { io->outputs.erase(io->outputs.begin() + remove); ed = true; }
                if (ImGui::Button("Add Output")) {
                    io->outputs.push_back({});
                    ed = true;
                }
                ImGui::TextDisabled("Inputs: Enable, Disable, Kill, TurnOn, TurnOff, SetPosition, SetVelocity, AddVelocity, SetAngularVelocity");
                break;
            }
            case ComponentType::Displacement: {
                auto* d = static_cast<DisplacementComponent*>(c);
                int oldRes = d->resolution;
                ed |= ImGui::DragInt("Resolution", &d->resolution, 1.0f, 2, 129);
                ed |= ImGui::DragFloat("Size X", &d->sizeX, 0.1f, 1.0f, 512.0f);
                ed |= ImGui::DragFloat("Size Z", &d->sizeZ, 0.1f, 1.0f, 512.0f);
                ed |= ImGui::DragFloat("Height Scale", &d->heightScale, 0.05f, 0.0f, 64.0f);
                ed |= ColorVec3("Albedo", d->material.albedo);
                ed |= ImGui::SliderFloat("Metallic", &d->material.metallic, 0, 1);
                ed |= ImGui::SliderFloat("Roughness", &d->material.roughness, 0, 1);
                if (d->resolution != oldRes) d->MarkDirty();
                if (ImGui::Button("Regenerate Surface")) d->MarkDirty();
                ImGui::TextDisabled("%d x %d height field", d->resolution, d->resolution);
                break;
            }
            case ComponentType::MeshCollider: {
                auto* m = static_cast<MeshCollider*>(c);
                ed |= AssetField(*this, "Mesh", m->meshPath, AssetKind::Mesh,
                                 {"builtin:cube", "builtin:sphere", "builtin:cylinder", "builtin:plane"});
                ed |= DragVec3("Center", m->center);
                ed |= ImGui::Checkbox("Trigger", &m->isTrigger);
                break;
            }
            case ComponentType::Joint: {
                auto* j = static_cast<Joint*>(c);
                int jt = (int)j->jointType;
                if (ImGui::Combo("Type", &jt, "Ball\0Hinge\0Fixed\0")) { j->jointType = (JointType)jt; ed = true; }
                ed |= ImGui::InputText("Connected (name, empty = world)", &j->connected);
                ed |= ImGui::DragFloat3("Anchor", &j->anchor.x, 0.05f);
                if (j->jointType == JointType::Hinge) {
                    ed |= ImGui::DragFloat3("Axis", &j->axis.x, 0.05f);
                    ed |= ImGui::Checkbox("Use Limits", &j->useLimits);
                    if (j->useLimits) {
                        ed |= ImGui::DragFloat("Min Angle", &j->minAngle, 0.5f, -180, 180);
                        ed |= ImGui::DragFloat("Max Angle", &j->maxAngle, 0.5f, -180, 180);
                    }
                }
                break;
            }
            case ComponentType::ParticleEmitter: {
                auto* e = static_cast<ParticleEmitter*>(c);
                ed |= ImGui::DragFloat("Rate (/s)", &e->rate, 0.5f, 0, 2000);
                ed |= ImGui::DragFloat("Lifetime", &e->lifetime, 0.05f, 0.05f, 60);
                ed |= ImGui::DragFloat("Speed", &e->speed, 0.05f, 0, 100);
                ed |= ImGui::SliderFloat("Speed Jitter", &e->speedJitter, 0, 1);
                ed |= ImGui::SliderFloat("Spread (deg)", &e->spreadDeg, 0, 180);
                ed |= ImGui::DragFloat("Gravity", &e->gravity, 0.05f, -50, 50);
                ed |= ImGui::DragFloat("Start Size", &e->startSize, 0.005f, 0.001f, 5);
                ed |= ImGui::DragFloat("End Size", &e->endSize, 0.005f, 0.001f, 5);
                ed |= ImGui::ColorEdit3("Start Color", &e->startColor.x, ImGuiColorEditFlags_HDR);
                ed |= ImGui::ColorEdit3("End Color", &e->endColor.x, ImGuiColorEditFlags_HDR);
                ed |= ImGui::DragInt("Max Particles", &e->maxParticles, 1, 1, 5000);
                ed |= ImGui::Checkbox("Loop", &e->loop);
                if (!e->loop) ed |= ImGui::DragFloat("Duration", &e->duration, 0.05f, 0.05f, 60);
                ed |= ImGui::Checkbox("Play On Awake", &e->playOnAwake);
                break;
            }
            case ComponentType::Animator: {
                auto* a = static_cast<Animator*>(c);
                ed |= ImGui::Checkbox("Loop", &a->loop);
                ed |= ImGui::Checkbox("Ping Pong", &a->pingPong);
                ed |= ImGui::Checkbox("Smooth", &a->smooth);
                ed |= ImGui::Checkbox("Play On Awake", &a->playOnAwake);
                ed |= ImGui::DragFloat("Speed", &a->speed, 0.05f, -10, 10);
                if (ImGui::Button("Add Key From Current Transform")) {
                    AnimKey k;
                    k.time = a->keys.empty() ? 0.0f : a->keys.back().time + 1.0f;
                    k.position = c->owner->transform.position;
                    k.euler = c->owner->transform.euler;
                    k.scale = c->owner->transform.scale;
                    a->keys.push_back(k);
                    ed = true;
                }
                int del = -1;
                for (size_t i = 0; i < a->keys.size(); ++i) {
                    ImGui::PushID((int)i);
                    auto& k = a->keys[i];
                    ed |= ImGui::DragFloat("t", &k.time, 0.05f, 0, 600);
                    ed |= ImGui::DragFloat3("pos", &k.position.x, 0.05f);
                    ed |= ImGui::DragFloat3("rot", &k.euler.x, 0.5f);
                    ed |= ImGui::DragFloat3("scale", &k.scale.x, 0.02f);
                    if (ImGui::SmallButton("Remove Key")) del = (int)i;
                    ImGui::PopID();
                    ImGui::Separator();
                }
                if (del >= 0) { a->keys.erase(a->keys.begin() + del); ed = true; }
                else std::sort(a->keys.begin(), a->keys.end(), [](const AnimKey& x, const AnimKey& y) { return x.time < y.time; });
                break;
            }
            case ComponentType::CharacterController: {
                auto* cc = static_cast<CharacterController*>(c);
                int mode = (int)cc->mode;
                const char* modes[] = {"First Person", "Third Person", "Top Down", "Free Fly", "Spectator", "Custom (script)"};
                if (ImGui::Combo("Mode", &mode, modes, IM_ARRAYSIZE(modes))) { cc->mode = (CharacterMode)mode; ed = true; }
                ed |= ImGui::Checkbox("Read Player Input", &cc->readInput);
                ImGui::SameLine();
                ed |= ImGui::Checkbox("Show Debug", &cc->showDebug);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("In play: draw the capsule, ground probe, contacts and velocity, and show a readout");
                if (ImGui::TreeNodeEx("Movement", ImGuiTreeNodeFlags_DefaultOpen)) {
                    ed |= ImGui::DragFloat("Walk Speed", &cc->walkSpeed, 0.05f, 0, 50);
                    ed |= ImGui::DragFloat("Sprint Speed", &cc->sprintSpeed, 0.05f, 0, 80);
                    ed |= ImGui::DragFloat("Crouch Speed", &cc->crouchSpeed, 0.05f, 0, 50);
                    ed |= ImGui::DragFloat("Acceleration", &cc->acceleration, 0.5f, 0, 500);
                    ed |= ImGui::DragFloat("Deceleration", &cc->deceleration, 0.5f, 0, 500);
                    ed |= ImGui::DragFloat("Air Acceleration", &cc->airAcceleration, 0.25f, 0, 200);
                    ed |= ImGui::DragFloat("Ground Friction", &cc->groundFriction, 0.1f, 0, 50);
                    ed |= ImGui::DragFloat("Air Friction", &cc->airFriction, 0.01f, 0, 10);
                    ed |= ImGui::DragFloat("Fly Speed", &cc->flySpeed, 0.1f, 0, 200);
                    ImGui::TreePop();
                }
                if (ImGui::TreeNodeEx("Jump & Gravity", ImGuiTreeNodeFlags_DefaultOpen)) {
                    ed |= ImGui::DragFloat("Jump Height", &cc->jumpHeight, 0.02f, 0, 20);
                    ed |= ImGui::DragFloat("Gravity", &cc->gravity, 0.1f, 0, 200);
                    ed |= ImGui::DragFloat("Max Fall Speed", &cc->maxFallSpeed, 0.5f, 0.1f, 500);
                    ed |= ImGui::DragFloat("Coyote Time", &cc->coyoteTime, 0.005f, 0, 1);
                    ed |= ImGui::DragFloat("Jump Buffer", &cc->jumpBuffer, 0.005f, 0, 1);
                    ed |= ImGui::SliderFloat("Jump Cut", &cc->jumpCutMultiplier, 0, 1);
                    ed |= ImGui::SliderInt("Air Jumps", &cc->maxAirJumps, 0, 8);
                    ImGui::TreePop();
                }
                if (ImGui::TreeNodeEx("Ground & Capsule", ImGuiTreeNodeFlags_DefaultOpen)) {
                    ed |= ImGui::SliderFloat("Max Slope", &cc->maxSlope, 0, 89, "%.0f deg");
                    ed |= ImGui::DragFloat("Step Height", &cc->stepHeight, 0.01f, 0, 2);
                    ed |= ImGui::DragFloat("Snap Distance", &cc->snapDistance, 0.01f, 0, 2);
                    ed |= ImGui::DragFloat("Skin Width", &cc->skinWidth, 0.001f, 0.001f, 0.1f, "%.3f");
                    ed |= ImGui::Checkbox("Respawn On Fall", &cc->respawnOnFall);
                    if (cc->respawnOnFall) ed |= ImGui::DragFloat("Fall Reset Y", &cc->fallResetY, 0.5f, -10000, 10000);
                    ed |= ImGui::DragFloat("Radius", &cc->radius, 0.01f, 0.05f, 5);
                    ed |= ImGui::DragFloat("Height", &cc->height, 0.01f, 0.1f, 10);
                    cc->height = std::max(cc->height, cc->radius * 2.0f);
                    ed |= DragVec3("Center", cc->center, 0.01f);
                    if (ImGui::SmallButton("Fit Center To Height")) { cc->center = Vec3(0, cc->height * 0.5f, 0); ed = true; }
                    ImGui::TreePop();
                }
                if (ImGui::TreeNodeEx("Camera", ImGuiTreeNodeFlags_DefaultOpen)) {
                    ed |= ImGui::DragFloat("Mouse Sensitivity", &cc->mouseSensitivity, 0.002f, 0.001f, 5);
                    ed |= ImGui::DragFloat("Min Pitch", &cc->minPitch, 0.5f, -89.9f, 0);
                    ed |= ImGui::DragFloat("Max Pitch", &cc->maxPitch, 0.5f, 0, 89.9f);
                    ed |= ImGui::DragFloat("Look Smoothing", &cc->lookSmoothing, 0.002f, 0, 1);
                    ed |= ImGui::DragFloat("Eye Height", &cc->eyeHeight, 0.01f, 0, 10);
                    ed |= DragVec3("Third Person Offset", cc->cameraOffset, 0.02f);
                    ed |= ImGui::DragFloat("Top Down Height", &cc->topDownHeight, 0.1f, 1, 200);
                    ed |= ImGui::InputText("Camera Object", &cc->cameraName);
                    ImGui::TreePop();
                }
                if (play != PlayState::Edit) {
                    Vec3 hv(cc->velocity.x, 0, cc->velocity.z);
                    ImGui::TextDisabled("speed %.2f m/s  vy %.2f  %s  slope %.1f", Length(hv), cc->velocity.y,
                                        cc->grounded ? "grounded" : "air", cc->slopeAngle);
                }
                break;
            }
            case ComponentType::Count:
                break;
            }
        }
        ImGui::PopID();
        if (!keep) remove = c;
    }
    if (reset && play == PlayState::Edit) { ResetComponent(*o, reset); ed = true; }
    if (remove && play == PlayState::Edit) { o->Remove(remove); ed = true; }

    ImGui::Separator();
    if (ImGui::Button("Add Component", ImVec2(-1, 0))) ImGui::OpenPopup("addcomp");
    if (ImGui::BeginPopup("addcomp")) {
        static std::string compQuery;
        if (ImGui::IsWindowAppearing()) { compQuery.clear(); ImGui::SetKeyboardFocusHere(); }
        ImGui::SetNextItemWidth(220);
        ImGui::InputTextWithHint("##compsearch", "Search components...", &compQuery);
        ImGui::Separator();
        for (ComponentType t : SearchComponentTypes(compQuery)) {
            std::string why;
            const bool can = CanAddComponent(*o, t, &why);
            if (ImGui::MenuItem(ComponentTypeName(t), nullptr, false, can && play == PlayState::Edit)) { o->Add(t); ed = true; ImGui::CloseCurrentPopup(); }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s", can ? ComponentDescription(t) : why.c_str());
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Presets")) {
            for (const auto& pr : ComponentPresets())
                if (ImGui::MenuItem(pr.title)) { ApplyComponentPreset(*o, pr.id); ed = true; ImGui::CloseCurrentPopup(); }
            ImGui::EndMenu();
        }
        const bool canPaste = componentClipboard.is_object() && play == PlayState::Edit;
        if (ImGui::MenuItem("Paste Component", nullptr, false, canPaste)) { PasteComponent(*o, componentClipboard); ed = true; ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
    if (ed) MarkEdited();
    ImGui::End();
}

} // namespace strata
