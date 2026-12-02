// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// 3D viewport: scene render, orbit/pan/zoom camera, picking, transform gizmos.
#include "Editor/EditorApp.h"
#include "Physics/PhysicsTools.h"
#include "Platform/Input.h"
#include "Core/Log.h"
#include "Assets/AssetManager.h"
#include "Renderer/Mesh.h"
#include "Runtime/ControllerDebug.h"
#include "Runtime/MenuUI.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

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
    // Rotation drag state: angle around the ring plane (or its screen projection
    // if the camera is nearly edge-on), integrated from mouse motion.
    Vec3 ringU, ringV;
    float lastAngle = 0.0f;
    float angleAccum = 0.0f;
    bool usePlane = false;
    Vec3 anchor;         // scale: world position of the fixed (opposite) face
    Vec3 anchorLocal;    // scale: that face's point in local, unscaled bounds space
    Vec3 startWorldScale;   // scale: world scale at drag start
    float extent0 = 1.0f;   // scale: world-space size along the dragged axis at drag start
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

// Local (unscaled) bounds of what the user sees: the mesh, else the collider, else a unit cube.
AABB LocalBounds(const GameObject& o) {
    AABB b;
    if (auto* mr = o.Get<MeshRenderer>()) {
        if (Mesh* m = AssetManager::Get().GetMesh(mr->meshPath)) b = m->Bounds();
    }
    if (!b.Valid() || b.min.x > b.max.x) {
        if (auto* bc = o.Get<BoxCollider>()) b = AABB(bc->center - bc->size * 0.5f, bc->center + bc->size * 0.5f);
        else if (auto* sc = o.Get<SphereCollider>()) b = AABB(sc->center - Vec3(sc->radius), sc->center + Vec3(sc->radius));
        else if (auto* mc = o.Get<MeshCollider>()) {
            if (Mesh* m = AssetManager::Get().GetMesh(mc->meshPath)) {
                b = m->Bounds();
                b.min += mc->center; b.max += mc->center;
            }
        }
    }
    if (!b.Valid() || b.min.x > b.max.x) b = AABB(Vec3(-0.5f), Vec3(0.5f));
    for (int k = 0; k < 3; ++k)   // keep degenerate axes (planes) grabbable
        if (b.max[k] - b.min[k] < 1e-3f) { b.min[k] -= 0.0005f; b.max[k] += 0.0005f; }
    return b;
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

void EditorApp::SetLookCapture(bool on) {
    if (lookCaptured == on) return;
    lookCaptured = on;
    Input::SetMouseCaptured(on);
}

void EditorApp::DrawViewport() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGuiWindowFlags vpFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    const bool fullscreenGame = mockBuild == 2;
    if (fullscreenGame) {
        ImGuiViewport* mv = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(mv->Pos);
        ImGui::SetNextWindowSize(mv->Size);
        vpFlags |= ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
    }
    bool open = ImGui::Begin("Viewport", nullptr, vpFlags);
    ImGui::PopStyleVar();
    if (!open) { ImGui::End(); return; }
    viewportVisible = true;

    // Unity-style Scene/Game tabs. Play mode switches to Game automatically.
    auto viewTabButton = [&](const char* label, ViewTab tab) {
        bool active = viewTab == tab;
        if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        if (ImGui::Button(label)) viewTab = tab;
        if (active) ImGui::PopStyleColor();
    };
    if (!fullscreenGame) {
    viewTabButton("Scene Editor", ViewTab::Scene);
    ImGui::SameLine();
    viewTabButton("Game View", ViewTab::Game);
    ImGui::SameLine();
    }
    if (!hideTooltips && !fullscreenGame)
        ImGui::TextDisabled(viewTab == ViewTab::Scene ? "editor camera  |  hold RMB or use arrow keys: look, WASD fly"
                                                       : (play == PlayState::Edit ? "game camera preview" : "running"));
    if (!fullscreenGame) ImGui::Separator();

    ImVec2 size = ImGui::GetContentRegionAvail();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    int w = std::max(16, (int)size.x), h = std::max(16, (int)size.y);
    viewportOrigin[0] = origin.x; viewportOrigin[1] = origin.y;
    viewportSize[0] = (float)w; viewportSize[1] = (float)h;
    if (viewFbo.Width() != w || viewFbo.Height() != h) viewFbo.Resize(w, h);

    bool playing = play != PlayState::Edit;
    bool gameView = viewTab == ViewTab::Game;
    bool sceneMode = !playing && !gameView;
    viewportSceneMode = sceneMode;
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
    // Hovered is false while another window (the tools overlay, a popup) covers the pointer,
    // so a right-click that begins there never starts a look capture.
    if (lookCaptured && (!sceneMode || !io.MouseDown[1] || !Input::IsWindowFocused())) SetLookCapture(false);
    else if (!lookCaptured && sceneMode && hovered && !io.WantTextInput && !g_drag.active &&
             ImGui::IsMouseClicked(1) && Input::IsWindowFocused())
        SetLookCapture(true);
    // Gameplay input (read by Lua and WeaponSystem through Input) is live only while the
    // running Game View is hovered; Frame() also requires the app window to be focused.
    gameplayInputActive = gameView && playing && hovered && !io.WantTextInput;
    ImVec2 mouse = io.MousePos;
    float u = (mouse.x - origin.x) / (float)w, v = (mouse.y - origin.y) / (float)h;

    // --- Hammer-style camera navigation and block/entity tools.
    // RMB = look, WASD = fly, Q/E/Ctrl/Space = vertical, Shift = boost.
    if (sceneMode && (hovered || lookCaptured) && !io.WantTextInput) {
        if (io.MouseDown[1] && !g_drag.active) fly.Look(io.MouseDelta.x, io.MouseDelta.y);
        if (io.MouseWheel != 0.0f) fly.Zoom(io.MouseWheel, viewMode != 0);

        float fwd = 0, side = 0, up = 0;
        if (ImGui::IsKeyDown(ImGuiKey_W)) fwd += 1;
        if (ImGui::IsKeyDown(ImGuiKey_S)) fwd -= 1;
        if (ImGui::IsKeyDown(ImGuiKey_D)) side += 1;
        if (ImGui::IsKeyDown(ImGuiKey_A)) side -= 1;
        if ((ImGui::IsKeyDown(ImGuiKey_E) && !io.KeyShift) || ImGui::IsKeyDown(ImGuiKey_Space)) up += 1;
        if (!io.KeyCtrl && !io.KeyAlt &&
            (ImGui::IsKeyDown(ImGuiKey_Q) || ImGui::IsKeyDown(ImGuiKey_C))) up -= 1;
        if (fwd || side || up) {
            float dt = std::min(io.DeltaTime, 0.05f);
            float mult = (io.KeyShift ? fly.boostMultiplier : 1.0f) * (io.KeyCtrl ? fly.slowMultiplier : 1.0f);
            fly.speed *= mult;
            fly.Move(fwd, side, up, dt, viewMode != 0);
            fly.speed /= mult;
        }
        {   // Arrow keys turn the camera so a trackpad user never needs the right-button drag.
            float lx = 0, ly = 0;
            if (ImGui::IsKeyDown(ImGuiKey_LeftArrow)) lx -= 1;
            if (ImGui::IsKeyDown(ImGuiKey_RightArrow)) lx += 1;
            if (ImGui::IsKeyDown(ImGuiKey_UpArrow)) ly -= 1;
            if (ImGui::IsKeyDown(ImGuiKey_DownArrow)) ly += 1;
            if ((lx || ly) && viewMode == 0) {
                float dt = std::min(io.DeltaTime, 0.05f);
                float rate = 360.0f * arrowLookSpeed * (io.KeyShift ? 2.0f : 1.0f) * dt;   // pixels-equivalent of mouse look
                fly.Look(lx * rate, ly * rate);
            }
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
        r.grid = false; r.outline = false;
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
    if (showPhysicsDebug) {
        std::vector<DebugLine> dl;
        PhysicsDebugOptions po; po.velocities = playing;
        CollectPhysicsDebugLines(scene, po, dl);
        for (const auto& l : dl) renderer.AddLine(l.a, l.b, l.color);
    }
    DrawNavigationOverlay(renderer);
    if (playing) ControllerDebug::QueueLines(scene, renderer, runtime.ControllerDebugAll());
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

        // Real local bounds of the selection scaled to world size. Scale handles sit on
        // the true faces; move arrows and rotate rings are sized to the extents.
        const AABB lb = LocalBounds(*sel);
        const Vec3 sw = Abs(sel->transform.WorldScale());
        auto facePoint = [&](int axis, int sign) {
            Vec3 f = lb.Center();
            f[axis] = sign > 0 ? lb.max[axis] : lb.min[axis];
            Vec3 p = pos;
            for (int k = 0; k < 3; ++k) p += axes[k] * (f[k] * sw[k]);
            return p;
        };
        // World-scaled distance from the pivot to the farthest bounds face on each axis.
        Vec3 reach;
        for (int k = 0; k < 3; ++k) reach[k] = std::max(std::fabs(lb.min[k]), std::fabs(lb.max[k])) * sw[k];

        struct Handle { int axis; int sign; ImVec2 tip; bool visible; };
        Handle handles[6];
        int handleCount = tool == GizmoTool::Scale ? 6 : 3;
        for (int i = 0; i < 3; ++i) {
            if (tool == GizmoTool::Scale) {
                handles[i * 2] = {i, 1, {}, false};
                handles[i * 2 + 1] = {i, -1, {}, false};
                handles[i * 2].visible = toPx(facePoint(i, 1), handles[i * 2].tip);
                handles[i * 2 + 1].visible = toPx(facePoint(i, -1), handles[i * 2 + 1].tip);
            } else if (tool == GizmoTool::Move) {
                handles[i] = {i, 1, {}, false};
                float moveLen = std::max(len, std::min(reach[i] + len * 0.35f, len * 4.0f));
                handles[i].visible = toPx(pos + axes[i] * moveLen, handles[i].tip);
            } else {
                // Rotate hit-testing uses rings, but the axis/sign pair is kept
                // here so an active drag highlights the correct ring.
                handles[i] = {i, 1, {}, false};
            }
        }

        // Rotate rings: one projected polyline circle per axis, in the plane
        // perpendicular to it, sized to the object's extents in that plane.
        constexpr int kRingSegs = 64;
        ImVec2 ring[3][kRingSegs + 1];
        bool ringVis[3][kRingSegs + 1] = {};
        if (tool == GizmoTool::Rotate) {
            for (int i = 0; i < 3; ++i) {
                int j = (i + 1) % 3, k = (i + 2) % 3;
                float r = std::sqrt(reach[j] * reach[j] + reach[k] * reach[k]) * 1.05f;
                r = std::clamp(r, len * 0.8f, len * 8.0f);
                for (int s = 0; s <= kRingSegs; ++s) {
                    float a = (float)s / kRingSegs * 6.2831853f;
                    ringVis[i][s] = toPx(pos + (axes[j] * std::cos(a) + axes[k] * std::sin(a)) * r, ring[i][s]);
                }
            }
        }

        int hoverHandle = -1;
        if (vis) {
            if (!g_drag.active && hovered) {
                float best = 10.0f;
                for (int i = 0; i < handleCount; ++i) {
                    float d = 1e9f;
                    if (tool == GizmoTool::Rotate) {
                        for (int s = 0; s < kRingSegs; ++s)
                            if (ringVis[i][s] && ringVis[i][s + 1]) d = std::min(d, DistToSegment(mouse, ring[i][s], ring[i][s + 1]));
                    } else if (handles[i].visible) {
                        d = tool == GizmoTool::Move ? DistToSegment(mouse, c0, handles[i].tip)
                                                    : DistToSegment(mouse, handles[i].tip, handles[i].tip) - 2.0f;
                    }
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
            if (tool == GizmoTool::Scale) {
                // Faint bounds box so the handles read as the object's real faces.
                ImVec2 cp[8]; bool cv[8];
                for (int c = 0; c < 8; ++c) {
                    Vec3 f((c & 1) ? lb.max.x : lb.min.x, (c & 2) ? lb.max.y : lb.min.y, (c & 4) ? lb.max.z : lb.min.z);
                    Vec3 p = pos;
                    for (int k = 0; k < 3; ++k) p += axes[k] * (f[k] * sw[k]);
                    cv[c] = toPx(p, cp[c]);
                }
                for (int c = 0; c < 8; ++c)
                    for (int bit = 1; bit < 8; bit <<= 1)
                        if (!(c & bit) && cv[c] && cv[c | bit]) dl->AddLine(cp[c], cp[c | bit], IM_COL32(255, 255, 255, 70), 1.0f);
            }
            if (tool == GizmoTool::Rotate) {
                for (int i = 0; i < 3; ++i) {
                    bool on = i == shown;
                    ImU32 col = on ? IM_COL32(255, 230, 80, 255) : kAxisCol[i];
                    for (int s = 0; s < kRingSegs; ++s)
                        if (ringVis[i][s] && ringVis[i][s + 1]) dl->AddLine(ring[i][s], ring[i][s + 1], col, on ? 4.0f : 2.5f);
                }
            } else {
                for (int i = 0; i < handleCount; ++i) {
                    if (!handles[i].visible) continue;
                    ImU32 col = (i == shown) ? IM_COL32(255, 230, 80, 255) : kAxisCol[handles[i].axis];
                    if (tool == GizmoTool::Move) arrow(c0, handles[i].tip, col);
                    else dl->AddRectFilled(ImVec2(handles[i].tip.x - 5, handles[i].tip.y - 5),
                                           ImVec2(handles[i].tip.x + 5, handles[i].tip.y + 5), col);
                }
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
            if (tool == GizmoTool::Rotate) {
                int i = g_drag.axis;
                g_drag.ringU = axes[(i + 1) % 3];
                g_drag.ringV = axes[(i + 2) % 3];
                Vec3 hit;
                if (IntersectPlane(ray, g_drag.startPos, g_drag.axisDir, hit)) {
                    g_drag.usePlane = true;
                    g_drag.lastAngle = std::atan2(Dot(hit - g_drag.startPos, g_drag.ringV),
                                                   Dot(hit - g_drag.startPos, g_drag.ringU));
                } else {
                    g_drag.usePlane = false;
                    g_drag.lastAngle = std::atan2(mouse.y - c0.y, mouse.x - c0.x);
                }
            }
            if (tool == GizmoTool::Scale) {
                int a = g_drag.axis;
                g_drag.startWorldScale = sw;
                // Opposite face (fixed anchor) and current world-space size along the axis.
                g_drag.anchor = facePoint(a, -g_drag.sign);
                g_drag.extent0 = std::max((lb.max[a] - lb.min[a]) * sw[a], 1e-4f);
                Vec3 fo = lb.Center();
                fo[a] = g_drag.sign > 0 ? lb.min[a] : lb.max[a];
                g_drag.anchorLocal = fo;
            }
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
                    // t is measured from the pivot's closest point; the handle starts on the face,
                    // so apply the drag delta to the world size of the object along this axis.
                    float ratio = ScaleDragRatio(g_drag.extent0, g_drag.sign * t, snapEnabled ? snapStep : 0.0f);
                    // Alt = uniform scale about the pivot. Both paths derive from the stored start
                    // state every frame, so pressing/releasing Alt mid-drag switches cleanly.
                    if (io.KeyAlt) {
                        sel->transform.scale = UniformScaleFrom(g_drag.startScale, ratio);
                        sel->transform.SetWorldPosition(g_drag.startPos);
                        char buf[48];
                        std::snprintf(buf, sizeof(buf), "Uniform x%.2f", ratio);
                        ImGui::GetForegroundDrawList()->AddText(ImVec2(io.MousePos.x + 16, io.MousePos.y + 12), IM_COL32(255, 160, 40, 255), buf);
                    } else {
                        sel->transform.scale = g_drag.startScale;
                        sel->transform.scale[ax] = std::max(1e-4f, g_drag.startScale[ax] * ratio);
                        // Keep the opposite face fixed while one side extends: put the anchor's local
                        // point back where it started using the new scale.
                        Vec3 off;
                        for (int k = 0; k < 3; ++k) {
                            float s = g_drag.startWorldScale[k] * (k == ax ? ratio : 1.0f);
                            off += axes[k] * (g_drag.anchorLocal[k] * s);
                        }
                        sel->transform.SetWorldPosition(g_drag.anchor - off);
                    }
                    MarkEdited();
                } else {
                    // Track the mouse's angular position around the projected ring.
                    // Integrating unwrapped deltas gives free continuous rotation and
                    // avoids a jump when the cursor crosses the +/-PI seam.
                    float current = g_drag.lastAngle;
                    bool valid = false;
                    if (g_drag.usePlane) {
                        Vec3 hit;
                        if (IntersectPlane(ray, g_drag.startPos, g_drag.axisDir, hit)) {
                            current = std::atan2(Dot(hit - g_drag.startPos, g_drag.ringV),
                                                 Dot(hit - g_drag.startPos, g_drag.ringU));
                            valid = true;
                        }
                    }
                    if (!valid) {
                        current = std::atan2(mouse.y - c0.y, mouse.x - c0.x);
                        valid = true;
                    }
                    if (valid) {
                        float delta = g_drag.lastAngle - current;
                        while (delta > 3.14159265f) delta -= 6.2831853f;
                        while (delta < -3.14159265f) delta += 6.2831853f;
                        g_drag.angleAccum -= delta;   // screen/plane angle -> object rotation
                        g_drag.lastAngle = current;
                        float deg = Degrees(g_drag.angleAccum);
                        if (snapEnabled) deg = Snap(deg, angleStep);
                        sel->transform.SetWorldRotation(
                            (Quat::FromAxisAngle(g_drag.axisDir, Radians(deg)) * g_drag.startRot).Normalized());
                        MarkEdited();
                    }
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
    if (gameView && playing && !runtime.MenuOpen()) DrawScriptHud(runtime, origin.x, origin.y, w, h);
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
    if (sceneMode && showViewportHelp && !hideTooltips) {
        const char* help = "Arrow keys / hold RMB: look  |  WASD fly  |  Alt: uniform scale";
        dl->AddText(ImVec2(origin.x + 10, origin.y + h - 22), IM_COL32(255, 255, 255, 150), help);
    }
    if (showFps) {
        char buf[64];
        std::snprintf(buf, sizeof buf, "%.0f fps  %d draws", fps, renderer.DrawCalls());
        dl->AddText(ImVec2(origin.x + 8, origin.y + 6), IM_COL32(255, 255, 255, 220), buf);
    }
    if (gameView && playing && !runtime.MenuOpen())
        ControllerDebug::DrawReadout(scene, dl, origin.x + 8, origin.y + (showFps ? 26.0f : 8.0f), io.DeltaTime,
                                     runtime.ControllerDebugAll());
    if (gameView && !fullscreenGame)
        dl->AddRect(origin, ImVec2(origin.x + w, origin.y + h), IM_COL32(255, 180, 60, 200), 0, 0, 3.0f);

    if (gameView && runtime.MenuOpen()) {
        MenuAction action;
        DrawGameMenu(runtime, scene, action);
        if (action.quit) { if (fullscreenGame) StopMockBuild(); else quit = true; }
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
