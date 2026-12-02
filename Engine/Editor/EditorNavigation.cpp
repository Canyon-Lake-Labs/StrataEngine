// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Navigation window: bake settings, regions, obstacles, test paths and AI debug overlay.
#include "Editor/EditorApp.h"
#include "AI/Navigation.h"
#include "Scene/GameObject.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>
#include <cmath>

namespace strata {

namespace {
struct NavUi {
    NavGrid grid;
    float minX = -20, minZ = -20, maxX = 20, maxZ = 20, cell = 1.0f, floorY = 0, step = 0.4f, agentH = 1.8f;
    float from[3] = {-15, 0, -15}, to[3] = {15, 0, 15};
    bool showGrid = true, showBlocked = true, showRegions = true, showPath = true, showMesh = false, smooth = true;
    std::vector<Vec3> path, raw;
    float pathCost = 0;
    std::string regionName = "Region", status;
    float rMin[2] = {0, 0}, rMax[2] = {4, 4}, rCost = 3.0f;
    bool rBlocked = false;
    float oMin[2] = {0, 0}, oMax[2] = {2, 2};
};
NavUi g;

void Box(SceneRenderer& r, const Vec3& a, const Vec3& b, float y, Vec3 c) {
    Vec3 p0(a.x, y, a.z), p1(b.x, y, a.z), p2(b.x, y, b.z), p3(a.x, y, b.z);
    r.AddLine(p0, p1, c); r.AddLine(p1, p2, c); r.AddLine(p2, p3, c); r.AddLine(p3, p0, c);
}

void Repath() {
    g.path.clear(); g.raw.clear(); g.pathCost = 0;
    if (!g.grid.Valid()) return;
    Vec3 f(g.from[0], g.from[1], g.from[2]), t(g.to[0], g.to[1], g.to[2]);
    g.raw = g.grid.FindPath(f, t);
    g.path = g.smooth ? g.grid.SmoothPath(f, g.raw) : g.raw;
    g.pathCost = g.grid.PathCost(f, g.raw);
    g.status = g.raw.empty() ? "No path" : "Path: " + std::to_string(g.path.size()) + " points (raw " + std::to_string(g.raw.size()) + ")";
}
} // namespace

void EditorApp::DrawNavigation() {
    if (!showNavigation) return;
    if (!ImGui::Begin("Navigation", &showNavigation)) { ImGui::End(); return; }

    ImGui::SeparatorText("Bake");
    ImGui::DragFloat2("Min X/Z", &g.minX, 0.5f);   // minX,minZ are adjacent
    ImGui::DragFloat2("Max X/Z", &g.maxX, 0.5f);
    ImGui::DragFloat("Cell size", &g.cell, 0.05f, 0.1f, 8.0f);
    ImGui::DragFloat("Floor Y", &g.floorY, 0.05f);
    ImGui::DragFloat("Step height", &g.step, 0.05f, 0, 5);
    ImGui::DragFloat("Agent height", &g.agentH, 0.05f, 0.1f, 10);
    if (ImGui::Button("Bake from scene")) {
        int w = std::max(1, (int)std::ceil((g.maxX - g.minX) / g.cell)), h = std::max(1, (int)std::ceil((g.maxZ - g.minZ) / g.cell));
        if ((long long)w * h > 1000000) g.status = "Grid too large (over 1M cells)";
        else {
            g.grid.Init(Vec3(g.minX, g.floorY, g.minZ), g.cell, w, h);
            g.grid.BuildFromScene(scene, g.floorY, g.step, g.agentH);
            g.status = "Baked " + std::to_string(w) + "x" + std::to_string(h) + " cells";
            Repath();
        }
    }
    if (g.grid.Valid()) {
        ImGui::SameLine();
        if (ImGui::Button("Clear dynamic")) { g.grid.ClearDynamic(); Repath(); }
    }

    if (g.grid.Valid()) {
        ImGui::SeparatorText("Regions");
        ImGui::InputText("Name", &g.regionName);
        ImGui::DragFloat2("Region min", g.rMin, 0.5f); ImGui::DragFloat2("Region max", g.rMax, 0.5f);
        ImGui::DragFloat("Cost", &g.rCost, 0.1f, 1, 100); ImGui::Checkbox("Blocked", &g.rBlocked);
        if (ImGui::Button("Add region")) {
            g.grid.AddRegion(g.regionName, Vec3(g.rMin[0], -1e4f, g.rMin[1]), Vec3(g.rMax[0], 1e4f, g.rMax[1]), g.rCost, g.rBlocked);
            Repath();
        }
        int del = -1;
        for (const auto& r : g.grid.Regions()) {
            ImGui::PushID(r.id);
            ImGui::Text("%s  cost %.1f%s", r.name.c_str(), r.cost, r.blocked ? "  blocked" : "");
            ImGui::SameLine(); if (ImGui::SmallButton("Remove")) del = r.id;
            ImGui::PopID();
        }
        if (del >= 0) { g.grid.RemoveRegion(del); Repath(); }

        ImGui::SeparatorText("Obstacles");
        ImGui::DragFloat2("Obstacle min", g.oMin, 0.5f); ImGui::DragFloat2("Obstacle max", g.oMax, 0.5f);
        if (ImGui::Button("Add obstacle")) {
            g.grid.AddObstacle(Vec3(g.oMin[0], -1e4f, g.oMin[1]), Vec3(g.oMax[0], 1e4f, g.oMax[1]));
            Repath();
        }
        del = -1;
        for (const auto& o : g.grid.Obstacles()) {
            ImGui::PushID(1000 + o.id);
            ImGui::Text("Obstacle %d  (%.1f,%.1f)-(%.1f,%.1f)", o.id, o.min.x, o.min.z, o.max.x, o.max.z);
            ImGui::SameLine(); if (ImGui::SmallButton("Remove")) del = o.id;
            ImGui::PopID();
        }
        if (del >= 0) { g.grid.RemoveObstacle(del); Repath(); }

        ImGui::SeparatorText("Test path");
        bool ch = ImGui::DragFloat3("From", g.from, 0.25f);
        ch |= ImGui::DragFloat3("To", g.to, 0.25f);
        ch |= ImGui::Checkbox("Smooth", &g.smooth);
        if (ch || ImGui::Button("Find path")) Repath();
        if (GameObject* sel = scene.PrimarySelection()) {
            if (ImGui::Button("From = selection")) { g.from[0] = sel->transform.position.x; g.from[1] = sel->transform.position.y; g.from[2] = sel->transform.position.z; Repath(); }
            ImGui::SameLine();
            if (ImGui::Button("To = selection")) { g.to[0] = sel->transform.position.x; g.to[1] = sel->transform.position.y; g.to[2] = sel->transform.position.z; Repath(); }
        }

        ImGui::SeparatorText("Debug");
        ImGui::Checkbox("Grid", &g.showGrid); ImGui::SameLine();
        ImGui::Checkbox("Blocked cells", &g.showBlocked); ImGui::SameLine();
        ImGui::Checkbox("Regions", &g.showRegions);
        ImGui::Checkbox("Path", &g.showPath); ImGui::SameLine();
        ImGui::Checkbox("Mesh rects", &g.showMesh);
        int blocked = 0;
        for (int z = 0; z < g.grid.Height(); ++z) for (int x = 0; x < g.grid.Width(); ++x) blocked += g.grid.Blocked(x, z);
        ImGui::Text("Cells %dx%d, blocked %d, regions %d, obstacles %d", g.grid.Width(), g.grid.Height(), blocked,
                    (int)g.grid.Regions().size(), (int)g.grid.Obstacles().size());
        if (!g.raw.empty()) ImGui::Text("Path cost %.2f", g.pathCost);
    }
    if (!g.status.empty()) ImGui::TextDisabled("%s", g.status.c_str());
    ImGui::End();
}

void EditorApp::DrawNavigationOverlay(SceneRenderer& renderer) {
    if (!showNavigation || !g.grid.Valid()) return;
    const NavGrid& n = g.grid;
    float cs = n.CellSize(), y = g.floorY + 0.05f;
    Vec3 org = n.CellCenter(0, 0, y);
    org.x -= cs * 0.5f; org.z -= cs * 0.5f;
    Vec3 red(0.9f, 0.2f, 0.2f), grey(0.3f, 0.3f, 0.35f);
    if (g.showGrid) {
        for (int x = 0; x <= n.Width(); ++x) renderer.AddLine(Vec3(org.x + x * cs, y, org.z), Vec3(org.x + x * cs, y, org.z + n.Height() * cs), grey);
        for (int z = 0; z <= n.Height(); ++z) renderer.AddLine(Vec3(org.x, y, org.z + z * cs), Vec3(org.x + n.Width() * cs, y, org.z + z * cs), grey);
    }
    if (g.showBlocked)
        for (int z = 0; z < n.Height(); ++z)
            for (int x = 0; x < n.Width(); ++x) {
                if (!n.Blocked(x, z)) continue;
                Vec3 a(org.x + x * cs, y, org.z + z * cs), b(a.x + cs, y, a.z + cs);
                renderer.AddLine(a, b, red); renderer.AddLine(Vec3(a.x, y, b.z), Vec3(b.x, y, a.z), red);
            }
    if (g.showRegions) {
        for (const auto& r : n.Regions()) Box(renderer, r.min, r.max, y + 0.02f, r.blocked ? red : Vec3(0.9f, 0.7f, 0.1f));
        for (const auto& o : n.Obstacles()) Box(renderer, o.min, o.max, y + 0.02f, Vec3(0.9f, 0.4f, 0.1f));
    }
    if (g.showMesh)
        for (const auto& r : n.BuildMesh())
            Box(renderer, Vec3(org.x + r.x * cs, 0, org.z + r.z * cs), Vec3(org.x + (r.x + r.w) * cs, 0, org.z + (r.z + r.h) * cs), y + 0.01f, Vec3(0.2f, 0.7f, 0.9f));
    if (g.showPath && !g.path.empty()) {
        Vec3 prev(g.from[0], g.from[1] + 0.1f, g.from[2]), c(0.2f, 1.0f, 0.3f);
        for (const auto& p : g.path) { Vec3 q(p.x, p.y + 0.1f, p.z); renderer.AddLine(prev, q, c); prev = q; }
    }
}

} // namespace strata
