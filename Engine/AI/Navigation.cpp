// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "AI/Navigation.h"
#include "Physics/Physics.h"
#include "Scene/Scene.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace strata {

void NavGrid::Init(const Vec3& origin, float cell, int w, int h) {
    m_origin = origin;
    m_cell = std::max(cell, 0.05f);
    m_w = std::clamp(w, 0, 1024);
    m_h = std::clamp(h, 0, 1024);
    m_blocked.assign((size_t)m_w * m_h, 0);
}

void NavGrid::WorldToCell(const Vec3& p, int& x, int& z) const {
    x = (int)std::floor((p.x - m_origin.x) / m_cell);
    z = (int)std::floor((p.z - m_origin.z) / m_cell);
}

Vec3 NavGrid::CellCenter(int x, int z, float y) const {
    return Vec3(m_origin.x + (x + 0.5f) * m_cell, y, m_origin.z + (z + 0.5f) * m_cell);
}

void NavGrid::BlockBox(const Vec3& mn, const Vec3& mx) {
    int x0, z0, x1, z1;
    WorldToCell(mn, x0, z0);
    WorldToCell(mx, x1, z1);
    for (int z = std::max(z0, 0); z <= std::min(z1, m_h - 1); ++z)
        for (int x = std::max(x0, 0); x <= std::min(x1, m_w - 1); ++x) SetBlocked(x, z, true);
}

void NavGrid::BuildFromScene(const Scene& scene, float floorY, float stepHeight, float agentHeight) {
    std::fill(m_blocked.begin(), m_blocked.end(), (uint8_t)0);
    for (auto& up : scene.Objects()) {
        const GameObject& o = *up;
        if (!o.ActiveInHierarchy() || !PhysicsWorld::HasCollider(o)) continue;
        if (auto* rb = o.Get<Rigidbody>(); rb && !rb->isStatic) continue;
        AABB b = PhysicsWorld::ColliderBounds(o);
        if (b.min.x > b.max.x) continue;
        if (b.max.y < floorY + stepHeight || b.min.y > floorY + agentHeight) continue;
        BlockBox(b.min, b.max);
    }
}

bool NavGrid::NearestFree(int& x, int& z) const {
    if (!Blocked(x, z)) return true;
    for (int r = 1; r <= 3; ++r)
        for (int dz = -r; dz <= r; ++dz)
            for (int dx = -r; dx <= r; ++dx)
                if (InBounds(x + dx, z + dz) && !Blocked(x + dx, z + dz)) { x += dx; z += dz; return true; }
    return false;
}

std::vector<Vec3> NavGrid::FindPath(const Vec3& from, const Vec3& to) const {
    std::vector<Vec3> out;
    if (!Valid()) return out;
    int sx, sz, gx, gz;
    WorldToCell(from, sx, sz);
    WorldToCell(to, gx, gz);
    if (!InBounds(sx, sz) || !InBounds(gx, gz) || !NearestFree(sx, sz) || !NearestFree(gx, gz)) return out;
    if (sx == gx && sz == gz) { out.push_back(to); return out; }

    const size_t n = (size_t)m_w * m_h;
    std::vector<float> g(n, 1e30f);
    std::vector<int> parent(n, -1);
    std::vector<uint8_t> closed(n, 0);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    auto idx = [&](int x, int z) { return z * m_w + x; };
    auto h = [&](int x, int z) {   // octile distance
        float dx = (float)std::abs(x - gx), dz = (float)std::abs(z - gz);
        return (dx + dz) + (1.41421356f - 2.0f) * std::min(dx, dz);
    };
    g[idx(sx, sz)] = 0;
    open.push({h(sx, sz), idx(sx, sz)});
    const int dxs[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dzs[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    bool found = false;
    while (!open.empty()) {
        int cur = open.top().second;
        open.pop();
        if (closed[cur]) continue;
        closed[cur] = 1;
        int cx = cur % m_w, cz = cur / m_w;
        if (cx == gx && cz == gz) { found = true; break; }
        for (int k = 0; k < 8; ++k) {
            int nx = cx + dxs[k], nz = cz + dzs[k];
            if (Blocked(nx, nz)) continue;
            if (k >= 4 && (Blocked(cx + dxs[k], cz) || Blocked(cx, cz + dzs[k]))) continue;   // no corner cutting
            int ni = idx(nx, nz);
            float ng = g[cur] + (k >= 4 ? 1.41421356f : 1.0f);
            if (ng < g[ni]) {
                g[ni] = ng;
                parent[ni] = cur;
                open.push({ng + h(nx, nz), ni});
            }
        }
    }
    if (!found) return out;
    std::vector<int> cells;
    for (int c = idx(gx, gz); c != -1; c = parent[c]) cells.push_back(c);
    std::reverse(cells.begin(), cells.end());
    for (size_t i = 1; i < cells.size(); ++i) out.push_back(CellCenter(cells[i] % m_w, cells[i] / m_w, to.y));
    out.back() = to;   // finish exactly on the requested goal
    return out;
}

}  // namespace strata
