// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// 3D viewport: scene render, orbit/pan/zoom camera, picking, transform gizmos.
#include "Editor/EditorApp.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>

namespace strata {

namespace {

struct GizmoDrag {
    bool active = false;
    int axis = -1;
    GizmoTool tool = GizmoTool::Move;
    float t0 = 0.0f;
    Vec3 startPos;
    Vec3 startScale;
    Quat startRot;
    Vec3 axisDir;
    float accum = 0.0f;
};
GizmoDrag g_drag;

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

    ImVec2 size = ImGui::GetContentRegionAvail();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    int w = std::max(16, (int)size.x), h = std::max(16, (int)size.y);
    if (viewFbo.Width() != w || viewFbo.Height() != h) viewFbo.Resize(w, h);

    bool playing = play != PlayState::Edit;
    // --- camera selection
    GameObject* gameCam = playing ? scene.FindPrimaryCamera() : nullptr;
    if (gameCam && gameCam->Get<CameraComponent>()) {
        auto* cc = gameCam->Get<CameraComponent>();
        camera.position = gameCam->transform.WorldPosition();
        camera.rotation = gameCam->transform.WorldRotation();
        camera.fovDeg = cc->fovDeg; camera.nearZ = cc->nearZ; camera.farZ = cc->farZ;
        camera.orthographic = cc->orthographic; camera.orthoSize = cc->orthoSize;
    } else {
        orbit.Apply(camera);
        camera.fovDeg = 60.0f; camera.nearZ = 0.05f; camera.farZ = 600.0f;
        camera.orthoSize = orbit.distance * 0.5f;
    }
    camera.aspect = (float)w / (float)h;

    // --- debug overlays
    if (rs.overlays) {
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
            if (!playing && o->Get<CameraComponent>()) {
                Vec3 p = o->transform.WorldPosition(), f = o->transform.Forward();
                renderer.AddLine(p, p + f * 1.2f, Vec3(0.8f, 0.8f, 0.9f));
                renderer.AddWireSphere(p, 0.2f, Vec3(0.8f, 0.8f, 0.9f));
            }
        }
    }

    RenderSettings r = rs;
    if (playing) { r.grid = false; r.outline = false; }
    renderer.Render(scene, camera, viewFbo, r);
    Framebuffer::BindDefault(window.FramebufferWidth(), window.FramebufferHeight());

    ImGui::Image((ImTextureID)(intptr_t)viewFbo.ColorTexture(), ImVec2((float)w, (float)h), ImVec2(0, 1), ImVec2(1, 0));
    bool hovered = ImGui::IsItemHovered();
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 mouse = io.MousePos;
    float u = (mouse.x - origin.x) / (float)w, v = (mouse.y - origin.y) / (float)h;

    // --- camera navigation (editor camera only)
    if (!playing && hovered && !g_drag.active) {
        if (io.MouseDown[1] || io.MouseDown[2]) {
            if (io.MouseDown[2] || io.KeyShift) orbit.Pan(camera, io.MouseDelta.x, io.MouseDelta.y);
            else orbit.Orbit(io.MouseDelta.x, io.MouseDelta.y);
        }
        if (io.MouseWheel != 0.0f) orbit.Zoom(io.MouseWheel);
    }

    // --- gizmo
    GameObject* sel = playing ? nullptr : scene.PrimarySelection();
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
            // keep the drag axis stable while dragging
            for (int i = 0; i < 3; ++i) if (i == g_drag.axis) axes[i] = g_drag.axisDir;
        }
        int hoverAxis = -1;
        ImVec2 tips[3];
        bool tipVis[3];
        for (int i = 0; i < 3; ++i) tipVis[i] = toPx(pos + axes[i] * len, tips[i]);
        if (vis) {
            if (!g_drag.active && hovered) {
                float best = 9.0f;
                for (int i = 0; i < 3; ++i) {
                    if (!tipVis[i]) continue;
                    float d = DistToSegment(mouse, c0, tips[i]);
                    if (d < best) { best = d; hoverAxis = i; }
                }
            }
            int shown = g_drag.active ? g_drag.axis : hoverAxis;
            for (int i = 0; i < 3; ++i) {
                if (!tipVis[i]) continue;
                ImU32 col = (i == shown) ? IM_COL32(255, 230, 80, 255) : kAxisCol[i];
                dl->AddLine(c0, tips[i], col, 3.0f);
                if (tool == GizmoTool::Move) dl->AddCircleFilled(tips[i], 6.0f, col);
                else if (tool == GizmoTool::Scale) dl->AddRectFilled(ImVec2(tips[i].x - 5, tips[i].y - 5), ImVec2(tips[i].x + 5, tips[i].y + 5), col);
                else dl->AddCircle(tips[i], 8.0f, col, 16, 3.0f);
            }
            dl->AddCircleFilled(c0, 4.0f, IM_COL32(255, 255, 255, 220));
        }
        gizmoHot = hoverAxis >= 0 || g_drag.active;

        Ray ray = camera.ScreenRay(u, v);
        if (!g_drag.active && hoverAxis >= 0 && ImGui::IsMouseClicked(0) && play == PlayState::Edit) {
            g_drag = GizmoDrag();
            g_drag.active = true;
            g_drag.axis = hoverAxis;
            g_drag.tool = tool;
            g_drag.axisDir = axes[hoverAxis];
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
                    float f = std::max(0.01f, 1.0f + t / len);
                    float ns = g_drag.startScale[ax] * f;
                    if (snapEnabled) ns = std::max(snapStep, Snap(ns, snapStep));
                    sel->transform.scale[ax] = ns;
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
    if (!playing && hovered && !gizmoHot && ImGui::IsMouseReleased(0) &&
        std::abs(io.MouseDelta.x) + std::abs(io.MouseDelta.y) < 4.0f &&
        ImGui::GetMouseDragDelta(0).x * ImGui::GetMouseDragDelta(0).x + ImGui::GetMouseDragDelta(0).y * ImGui::GetMouseDragDelta(0).y < 16.0f) {
        PickHit hit = SceneRenderer::Pick(scene, camera.ScreenRay(u, v));
        if (hit.object) scene.Select(hit.object, io.KeyCtrl);
        else if (!io.KeyCtrl) scene.ClearSelection();
    }

    // --- overlays
    if (showFps) {
        char buf[64];
        std::snprintf(buf, sizeof buf, "%.0f fps  %d draws", fps, renderer.DrawCalls());
        dl->AddText(ImVec2(origin.x + 8, origin.y + 6), IM_COL32(255, 255, 255, 220), buf);
    }
    if (playing)
        dl->AddRect(origin, ImVec2(origin.x + w, origin.y + h), IM_COL32(255, 180, 60, 200), 0, 0, 3.0f);
    ImGui::End();
}

} // namespace strata
