// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// 3D viewport: scene render, orbit/pan/zoom camera, picking, transform gizmos.
#include "Editor/EditorApp.h"
#include "Core/Log.h"
#include "Runtime/MenuUI.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>

namespace strata {

namespace {

struct GizmoDrag {
    bool active = false;
    int axis = -1;
    int sign = 1;
    GizmoTool tool = GizmoTool::Move;
    float t0 = 0.0f;
    Vec3 startPos;
    Vec3 startScale;
    Quat startRot;
    Vec3 axisDir;
    float accum = 0.0f;
};
GizmoDrag g_drag;

struct BlockDrag {
    bool active = false;
    Vec3 start;
    Vec3 end;
};
BlockDrag g_block;

float Snap(float v, float step);

bool IntersectGround(const Ray& ray, Vec3& out) {
    if (std::fabs(ray.direction.y) < 1e-5f) return false;
    float t = -ray.origin.y / ray.direction.y;
    if (t <= 0.0f) return false;
    out = ray.At(t);
    out.y = 0.0f;
    return true;
}

bool IntersectPlane(const Ray& ray, const Vec3& p, const Vec3& n, Vec3& out) {
    float denom = Dot(ray.direction, n);
    if (std::fabs(denom) < 1e-5f) return false;
    float t = Dot(p - ray.origin, n) / denom;
    if (t <= 0.0f) return false;
    out = ray.At(t);
    return true;
}

bool ViewPlanePoint(const Ray& ray, int viewMode, const FlyCamera& fly, Vec3& out) {
    if (viewMode == 1) return IntersectPlane(ray, {0, 0, 0}, {0, 1, 0}, out) && (out.y = 0.0f, true);
    if (viewMode == 2) return IntersectPlane(ray, {0, 0, fly.position.z}, {0, 0, 1}, out);
    if (viewMode == 3) return IntersectPlane(ray, {fly.position.x, 0, 0}, {1, 0, 0}, out);
    return IntersectGround(ray, out);
}

void ComputeBlockBounds(const Vec3& a, const Vec3& b, int viewMode, float step, Vec3& mn, Vec3& mx) {
    mn = Min(a, b);
    mx = Max(a, b);
    if (viewMode == 0) {
        mx.y = std::max(1.0f, mx.y);
    } else if (viewMode == 1) {   // top: X/Z are the rectangle, Y is thickness
        mn.y = 0.0f;
        mx.y = std::max(1.0f, step * 4.0f);
    } else if (viewMode == 2) {   // front: X/Y are the rectangle, Z is thickness
        float z = (a.z + b.z) * 0.5f;
        float depth = std::max(0.5f, step * 4.0f);
        mn.z = z - depth * 0.5f;
        mx.z = z + depth * 0.5f;
    } else {                      // right: Y/Z are the rectangle, X is thickness
        float x = (a.x + b.x) * 0.5f;
        float depth = std::max(0.5f, step * 4.0f);
        mn.x = x - depth * 0.5f;
        mx.x = x + depth * 0.5f;
    }
}

Vec3 SnapPoint(Vec3 p, bool snap, float step) {
    if (snap) {
        p.x = Snap(p.x, step);
        p.y = Snap(p.y, step);
        p.z = Snap(p.z, step);
    }
    return p;
}

// Parameter along the line (p + t*a) closest to the ray.
float ClosestOnAxis(const Ray& r, const Vec3& p, const Vec3& a) {
    Vec3 w0 = r.origin - p;
    float b = Dot(r.direction, a), d = Dot(r.direction, w0), e = Dot(a, w0);
    float denom = 1.0f - b * b;
    if (denom < 1e-4f) return 0.0f;
    return (e - b * d) / denom;
}

float DistToSegment(ImVec2 p, ImVec2 a, ImVec2 b) {
    float vx = b.x - a.x, vy = b.y - a.y, wx = p.x - a.x, wy = p.y - a.y;
    float l2 = vx * vx + vy * vy;
    float t = l2 > 0 ? std::clamp((wx * vx + wy * vy) / l2, 0.0f, 1.0f) : 0.0f;
    float dx = a.x + vx * t - p.x, dy = a.y + vy * t - p.y;
    return std::sqrt(dx * dx + dy * dy);
}

const ImU32 kAxisCol[3] = {IM_COL32(230, 70, 70, 255), IM_COL32(90, 210, 90, 255), IM_COL32(80, 130, 240, 255)};

float Snap(float v, float step) { return std::round(v / step) * step; }

} // namespace

void EditorApp::DrawViewport() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    bool open = ImGui::Begin("Viewport", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    if (!open) { ImGui::End(); return; }

    // Unity-style Scene/Game tabs. Play mode switches to Game automatically.
    auto viewTabButton = [&](const char* label, ViewTab tab) {
        bool active = viewTab == tab;
        if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        if (ImGui::Button(label)) viewTab = tab;
        if (active) ImGui::PopStyleColor();
    };
    viewTabButton("Scene Editor", ViewTab::Scene);
    ImGui::SameLine();
    viewTabButton("Game View", ViewTab::Game);
    ImGui::SameLine();
    ImGui::TextDisabled(viewTab == ViewTab::Scene ? "editor camera  |  RMB look, WASD fly"
                                                   : (play == PlayState::Edit ? "game camera preview" : "running"));
    ImGui::Separator();

    ImVec2 size = ImGui::GetContentRegionAvail();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    int w = std::max(16, (int)size.x), h = std::max(16, (int)size.y);
    if (viewFbo.Width() != w || viewFbo.Height() != h) viewFbo.Resize(w, h);

    bool playing = play != PlayState::Edit;
    bool gameView = viewTab == ViewTab::Game;
    bool sceneMode = !playing && !gameView;
    // --- camera selection
    GameObject* gameCam = gameView ? scene.FindPrimaryCamera() : nullptr;
    if (gameCam && gameCam->Get<CameraComponent>()) {
        auto* cc = gameCam->Get<CameraComponent>();
        camera.position = gameCam->transform.WorldPosition();
        camera.rotation = gameCam->transform.WorldRotation();
        camera.fovDeg = cc->fovDeg; camera.nearZ = cc->nearZ; camera.farZ = cc->farZ;
        camera.orthographic = cc->orthographic; camera.orthoSize = cc->orthoSize;
    } else if (gameView) {
        camera.position = {0, 5, 12};
        camera.rotation = Quat::FromEuler({-18, 0, 0});
        camera.fovDeg = 60.0f; camera.nearZ = 0.05f; camera.farZ = 1000.0f;
        camera.orthographic = false;
    } else {
        fly.Apply(camera);
        camera.orthographic = viewMode != 0;
        camera.orthoSize = fly.orthoSize;
        camera.fovDeg = 70.0f; camera.nearZ = 0.05f; camera.farZ = 1000.0f;
    }
    camera.aspect = (float)w / (float)h;

    ImGuiIO& io = ImGui::GetIO();
    bool hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
    ImVec2 mouse = io.MousePos;
    float u = (mouse.x - origin.x) / (float)w, v = (mouse.y - origin.y) / (float)h;

    // --- Hammer-style camera navigation and block/entity tools.
    // RMB = look, WASD = fly, Q/E/Ctrl/Space = vertical, Shift = boost.
    if (sceneMode && hovered && !io.WantTextInput) {
        if (io.MouseDown[1] && !g_drag.active) fly.Look(io.MouseDelta.x, io.MouseDelta.y);
        if (io.MouseWheel != 0.0f) fly.Zoom(io.MouseWheel, viewMode != 0);

        float fwd = 0, side = 0, up = 0;
        if (ImGui::IsKeyDown(ImGuiKey_W)) fwd += 1;
        if (ImGui::IsKeyDown(ImGuiKey_S)) fwd -= 1;
        if (ImGui::IsKeyDown(ImGuiKey_D)) side += 1;
        if (ImGui::IsKeyDown(ImGuiKey_A)) side -= 1;
        if ((ImGui::IsKeyDown(ImGuiKey_E) && !io.KeyShift) || ImGui::IsKeyDown(ImGuiKey_Space)) up += 1;
        if (ImGui::IsKeyDown(ImGuiKey_Q) || ImGui::IsKeyDown(ImGuiKey_C)) up -= 1;
        if (fwd || side || up) {
            float dt = std::min(io.DeltaTime, 0.05f);
            float mult = (io.KeyShift ? fly.boostMultiplier : 1.0f) * (io.KeyCtrl ? fly.slowMultiplier : 1.0f);
            fly.speed *= mult;
            fly.Move(fwd, side, up, dt, viewMode != 0);
            fly.speed /= mult;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_F, false)) FocusSelection();

        Ray ray = camera.ScreenRay(Clamp(u, 0.0f, 1.0f), Clamp(v, 0.0f, 1.0f));
        if (editorTool == EditorTool::Block) {
            if (ImGui::IsMouseClicked(0) && !io.KeyAlt) {
                Vec3 p;
                if (ViewPlanePoint(ray, viewMode, fly, p)) {
                    g_block.active = true;
                    g_block.start = SnapPoint(p, snapEnabled, snapStep);
                    g_block.end = g_block.start;
                }
            }
            if (g_block.active) {
                Vec3 p;
                if (ViewPlanePoint(ray, viewMode, fly, p)) g_block.end = SnapPoint(p, snapEnabled, snapStep);
                if (ImGui::IsMouseReleased(0)) {
                    Vec3 mn, mx;
                    ComputeBlockBounds(g_block.start, g_block.end, viewMode, snapStep, mn, mx);
                    if (mx.x - mn.x < 0.05f) mx.x = mn.x + snapStep;
                    if (mx.z - mn.z < 0.05f) mx.z = mn.z + snapStep;
                    if (mx.y - mn.y < 0.05f) mx.y = mn.y + snapStep;
                    CreateBlock(mn, mx);
                    g_block.active = false;
                }
            }
        } else if (editorTool == EditorTool::Entity) {
            if (ImGui::IsMouseClicked(0) && !io.KeyAlt) {
                Vec3 p;
                if (viewMode != 0) {
                    if (!ViewPlanePoint(ray, viewMode, fly, p)) p = Vec3(0);
                } else {
                    PickHit surface = SceneRenderer::Pick(scene, ray);
                    bool onSurface = surface.object && surface.distance > 0.0f;
                    if (onSurface) p = ray.At(surface.distance + 0.15f);
                    else if (!IntersectGround(ray, p)) p = Vec3(0);
                }
                static const char* kinds[] = {"weapon_rifle", "weapon_physgun", "light_point", "light_spot", "light_dir", "camera", "cube", "sphere"};
                p = SnapPoint(p, snapEnabled, snapStep);
                GameObject* o = CreateObjectAt(kinds[Clamp(entityPalette, 0, 7)], p);
                if (o) o->transform.position = p;
            }
        }
    }
    if (g_block.active) {
        Vec3 mn, mx;
        ComputeBlockBounds(g_block.start, g_block.end, viewMode, snapStep, mn, mx);
        renderer.AddWireBox(Mat4::Identity(), (mn + mx) * 0.5f, mx - mn, Vec3(1.0f, 0.75f, 0.2f));
    }

    // --- debug overlays
    if (rs.overlays && sceneMode) {
        for (auto& up : scene.Objects()) {
            GameObject* o = up.get();
            if (!o->ActiveInHierarchy()) continue;
            Mat4 wm = o->transform.WorldMatrix();
            bool sel = scene.IsSelected(o);
            if (auto* b = o->Get<BoxCollider>()) renderer.AddWireBox(wm, b->center, b->size, sel ? Vec3(0.3f, 1, 0.3f) : Vec3(0.2f, 0.5f, 0.2f));
            if (auto* s = o->Get<SphereCollider>()) renderer.AddWireSphere(wm.TransformPoint(s->center), s->radius * std::max({o->transform.WorldScale().x, o->transform.WorldScale().y, o->transform.WorldScale().z}), sel ? Vec3(0.3f, 1, 0.3f) : Vec3(0.2f, 0.5f, 0.2f));
            if (auto* l = o->Get<LightComponent>()) {
                Vec3 p = o->transform.WorldPosition();
                Vec3 col = l->color;
                if (l->lightType == LightType::Point) { if (sel) renderer.AddWireSphere(p, l->range, col); renderer.AddWireSphere(p, 0.15f, col); }
                else { renderer.AddLine(p, p + o->transform.Forward() * 1.5f, col); renderer.AddWireSphere(p, 0.15f, col); }
            }
            if (sceneMode && o->Get<CameraComponent>()) {
                Vec3 p = o->transform.WorldPosition(), f = o->transform.Forward();
                renderer.AddLine(p, p + f * 1.2f, Vec3(0.8f, 0.8f, 0.9f));
                renderer.AddWireSphere(p, 0.2f, Vec3(0.8f, 0.8f, 0.9f));
            }
        }
    }

    RenderSettings r = rs;
    if (sceneMode && viewMode != 0) {
        // The perspective renderer still uses one grid plane. Orthographic
        // Hammer-style views get an explicit construction grid on their plane.
        r.grid = false;
        const float extent = 40.0f;
        const float step = std::max(0.25f, snapStep);
        int count = (int)(extent / step);
        Vec3 c = fly.position;
        if (viewMode == 1) {
            for (int i = -count; i <= count; ++i) {
                float x = std::round(c.x / step) * step + i * step;
                float z = std::round(c.z / step) * step;
                renderer.AddLine({x, 0, z - extent}, {x, 0, z + extent}, i % 5 == 0 ? Vec3(0.36, 0.39, 0.44) : Vec3(0.20, 0.22, 0.26));
                renderer.AddLine({x - extent, 0, z + i * step}, {x + extent, 0, z + i * step}, i % 5 == 0 ? Vec3(0.36, 0.39, 0.44) : Vec3(0.20, 0.22, 0.26));
            }
        } else if (viewMode == 2) {
            for (int i = -count; i <= count; ++i) {
                float x = std::round(c.x / step) * step + i * step;
                float y = std::round(c.y / step) * step;
                renderer.AddLine({x, y - extent, c.z}, {x, y + extent, c.z}, i % 5 == 0 ? Vec3(0.36, 0.39, 0.44) : Vec3(0.20, 0.22, 0.26));
                renderer.AddLine({x - extent, y + i * step, c.z}, {x + extent, y + i * step, c.z}, i % 5 == 0 ? Vec3(0.36, 0.39, 0.44) : Vec3(0.20, 0.22, 0.26));
            }
        } else {
            for (int i = -count; i <= count; ++i) {
                float z = std::round(c.z / step) * step + i * step;
                float y = std::round(c.y / step) * step;
                renderer.AddLine({c.x, y - extent, z}, {c.x, y + extent, z}, i % 5 == 0 ? Vec3(0.36, 0.39, 0.44) : Vec3(0.20, 0.22, 0.26));
                renderer.AddLine({c.x, y + i * step, z - extent}, {c.x, y + i * step, z + extent}, i % 5 == 0 ? Vec3(0.36, 0.39, 0.44) : Vec3(0.20, 0.22, 0.26));
            }
        }
    }
    if (gameView) {
        r.grid = false; r.outline = false; r.overlays = false;
        Mesh* vmMesh = nullptr;
        Mat4 vmModel;
        Material vmMaterial;
        float vmFov = 54.0f;
        if (viewModelEnabled && runtime.Weapons().BuildViewModel(scene, camera, vmMesh, vmModel, vmMaterial, vmFov))
            renderer.SetViewModel(vmMesh, vmModel, vmMaterial, vmFov);
        else
            renderer.ClearViewModel();
        if (playing)
            for (const auto& beam : runtime.Weapons().Beams())
                renderer.AddLine(beam.a, beam.b, beam.color);
    } else {
        renderer.ClearViewModel();
    }
    renderer.Render(scene, camera, viewFbo, r);
    Framebuffer::BindDefault(window.FramebufferWidth(), window.FramebufferHeight());

    ImGui::Image((ImTextureID)(intptr_t)viewFbo.ColorTexture(), ImVec2((float)w, (float)h), ImVec2(0, 1), ImVec2(1, 0));
    hovered = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // --- gizmo
    GameObject* sel = sceneMode ? scene.PrimarySelection() : nullptr;
    bool gizmoHot = false;
    if (sel) {
        Vec3 pos = sel->transform.WorldPosition();
        float len = camera.orthographic ? camera.orthoSize * 0.35f : Length(pos - camera.position) * 0.18f;
        Quat rot = (localSpace || tool == GizmoTool::Scale) ? sel->transform.WorldRotation() : Quat();
        Vec3 axes[3] = {rot * Vec3(1, 0, 0), rot * Vec3(0, 1, 0), rot * Vec3(0, 0, 1)};
        auto toPx = [&](const Vec3& p, ImVec2& out) {
            Vec3 s = camera.WorldToScreen(p);
            out = ImVec2(origin.x + s.x * w, origin.y + s.y * h);
            return s.z >= 0.0f;
        };
        ImVec2 c0;
        bool vis = toPx(pos, c0);
        if (g_drag.active) {
            for (int i = 0; i < 3; ++i) if (i == g_drag.axis) axes[i] = g_drag.axisDir;
        }

        struct Handle { int axis; int sign; ImVec2 tip; bool visible; };
        Handle handles[6];
        int handleCount = tool == GizmoTool::Scale ? 6 : 3;
        const float handleLen = tool == GizmoTool::Scale ? len * 0.62f : len;
        for (int i = 0; i < 3; ++i) {
            if (tool == GizmoTool::Scale) {
                handles[i * 2] = {i, 1, {}, false};
                handles[i * 2 + 1] = {i, -1, {}, false};
                handles[i * 2].visible = toPx(pos + axes[i] * handleLen, handles[i * 2].tip);
                handles[i * 2 + 1].visible = toPx(pos - axes[i] * handleLen, handles[i * 2 + 1].tip);
            } else {
                handles[i] = {i, 1, {}, false};
                handles[i].visible = toPx(pos + axes[i] * handleLen, handles[i].tip);
            }
        }

        int hoverHandle = -1;
        if (vis) {
            if (!g_drag.active && hovered) {
                float best = 10.0f;
                for (int i = 0; i < handleCount; ++i) {
                    if (!handles[i].visible) continue;
                    float d = DistToSegment(mouse, c0, handles[i].tip);
                    if (d < best) { best = d; hoverHandle = i; }
                }
            }
            int shown = -1;
            if (g_drag.active) {
                for (int i = 0; i < handleCount; ++i)
                    if (handles[i].axis == g_drag.axis && handles[i].sign == g_drag.sign) shown = i;
            } else shown = hoverHandle;

            auto arrow = [&](ImVec2 a, ImVec2 b, ImU32 col) {
                dl->AddLine(a, b, col, 3.0f);
                float dx = b.x - a.x, dy = b.y - a.y;
                float l = std::sqrt(dx * dx + dy * dy);
                if (l < 1.0f) return;
                dx /= l; dy /= l;
                ImVec2 p1(b.x - dx * 12.0f - dy * 5.0f, b.y - dy * 12.0f + dx * 5.0f);
                ImVec2 p2(b.x - dx * 12.0f + dy * 5.0f, b.y - dy * 12.0f - dx * 5.0f);
                dl->AddTriangleFilled(b, p1, p2, col);
            };
            for (int i = 0; i < handleCount; ++i) {
                if (!handles[i].visible) continue;
                ImU32 col = (i == shown) ? IM_COL32(255, 230, 80, 255) : kAxisCol[handles[i].axis];
                if (tool == GizmoTool::Move) arrow(c0, handles[i].tip, col);
                else if (tool == GizmoTool::Scale) {
                    dl->AddLine(c0, handles[i].tip, col, 2.0f);
                    dl->AddRectFilled(ImVec2(handles[i].tip.x - 5, handles[i].tip.y - 5),
                                      ImVec2(handles[i].tip.x + 5, handles[i].tip.y + 5), col);
                } else dl->AddCircle(handles[i].tip, 8.0f, col, 16, 3.0f);
            }
            dl->AddCircleFilled(c0, 4.0f, IM_COL32(255, 255, 255, 220));
        }
        gizmoHot = hoverHandle >= 0 || g_drag.active;

        Ray ray = camera.ScreenRay(u, v);
        if (!g_drag.active && hoverHandle >= 0 && ImGui::IsMouseClicked(0) && play == PlayState::Edit) {
            g_drag = GizmoDrag();
            g_drag.active = true;
            g_drag.axis = handles[hoverHandle].axis;
            g_drag.sign = handles[hoverHandle].sign;
            g_drag.tool = tool;
            g_drag.axisDir = axes[g_drag.axis];
            g_drag.startPos = sel->transform.WorldPosition();
            g_drag.startScale = sel->transform.scale;
            g_drag.startRot = sel->transform.WorldRotation();
            g_drag.t0 = ClosestOnAxis(ray, g_drag.startPos, g_drag.axisDir);
        }
        if (g_drag.active) {
            if (!ImGui::IsMouseDown(0)) {
                g_drag.active = false;
            } else {
                int ax = g_drag.axis;
                if (g_drag.tool == GizmoTool::Move) {
                    float t = ClosestOnAxis(ray, g_drag.startPos, g_drag.axisDir) - g_drag.t0;
                    if (snapEnabled) t = Snap(t, snapStep);
                    sel->transform.SetWorldPosition(g_drag.startPos + g_drag.axisDir * t);
                    MarkEdited();
                } else if (g_drag.tool == GizmoTool::Scale) {
                    float t = ClosestOnAxis(ray, g_drag.startPos, g_drag.axisDir) - g_drag.t0;
                    float ns = g_drag.startScale[ax] + g_drag.sign * t;
                    ns = std::max(0.01f, ns);
                    if (snapEnabled) ns = std::max(snapStep, Snap(ns, snapStep));
                    float delta = ns - g_drag.startScale[ax];
                    sel->transform.scale[ax] = ns;
                    // Keep the opposite face fixed while one side extends.
                    sel->transform.SetWorldPosition(g_drag.startPos + axes[ax] * (g_drag.sign * delta * 0.5f));
                    MarkEdited();
                } else {
                    g_drag.accum += io.MouseDelta.x * 0.5f;
                    float deg = snapEnabled ? Snap(g_drag.accum, angleStep) : g_drag.accum;
                    sel->transform.SetWorldRotation((Quat::FromAxisAngle(g_drag.axisDir, Radians(deg)) * g_drag.startRot).Normalized());
                    MarkEdited();
                }
            }
        }
    }

    // --- picking
    if (sceneMode && editorTool == EditorTool::Select && hovered && !gizmoHot && ImGui::IsMouseReleased(0) &&
        std::abs(io.MouseDelta.x) + std::abs(io.MouseDelta.y) < 4.0f &&
        ImGui::GetMouseDragDelta(0).x * ImGui::GetMouseDragDelta(0).x + ImGui::GetMouseDragDelta(0).y * ImGui::GetMouseDragDelta(0).y < 16.0f) {
        PickHit hit = SceneRenderer::Pick(scene, camera.ScreenRay(u, v));
        if (hit.object) scene.Select(hit.object, io.KeyCtrl);
        else if (!io.KeyCtrl) scene.ClearSelection();
    }

    // --- overlays
    if (gameView && playing) {
        if (auto* weapon = runtime.Weapons().Active(scene); weapon && weapon->crosshair) {
            ImVec2 c(origin.x + w * 0.5f, origin.y + h * 0.5f);
            const ImVec2 cross[4][2] = {
                {{c.x - 9, c.y}, {c.x - 2, c.y}}, {{c.x + 2, c.y}, {c.x + 9, c.y}},
                {{c.x, c.y - 9}, {c.x, c.y - 2}}, {{c.x, c.y + 2}, {c.x, c.y + 9}}};
            for (auto& l : cross) dl->AddLine(l[0], l[1], IM_COL32(15, 15, 20, 210), 4.0f);
            for (auto& l : cross) dl->AddLine(l[0], l[1], IM_COL32(255, 255, 255, 235), 2.0f);
            char hud[96];
            if (weapon->infiniteAmmo) std::snprintf(hud, sizeof hud, "%s  [INF]", weapon->printName.c_str());
            else std::snprintf(hud, sizeof hud, "%s  %d / %d", weapon->printName.c_str(), weapon->ammoInClip, weapon->reserveAmmo);
            dl->AddText(ImVec2(origin.x + 14, origin.y + h - 28), IM_COL32(255, 255, 255, 220), hud);
        }
    }
    if (showFps) {
        char buf[64];
        std::snprintf(buf, sizeof buf, "%.0f fps  %d draws", fps, renderer.DrawCalls());
        dl->AddText(ImVec2(origin.x + 8, origin.y + 6), IM_COL32(255, 255, 255, 220), buf);
    }
    if (gameView)
        dl->AddRect(origin, ImVec2(origin.x + w, origin.y + h), IM_COL32(255, 180, 60, 200), 0, 0, 3.0f);

    if (gameView && runtime.MenuOpen()) {
        MenuAction action;
        DrawGameMenu(runtime, scene, action);
        if (action.quit) quit = true;
        if (action.restart) { Stop(); Play(); }
        if (!action.scene.empty()) {
            Stop();
            if (OpenScene(action.scene)) Play();
        }
        if (!action.script.empty()) {
            std::string runError;
            if (!runtime.RunScriptFile(action.script, &runError))
                STRATA_ERROR("Menu script '{}': {}", action.script, runError);
        }
    }
    ImGui::End();
}

} // namespace strata
