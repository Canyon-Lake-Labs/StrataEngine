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
    m_base.assign((size_t)m_w * m_h, 0);
    m_blocked.assign((size_t)m_w * m_h, 0);
    m_cost.assign((size_t)m_w * m_h, 1.0f);
    m_regions.clear();
    m_obstacles.clear();
}

void NavGrid::SetBlocked(int x, int z, bool b) {
    if (!InBounds(x, z)) return;
    m_base[(size_t)z * m_w + x] = b;
    Recompute();
}

void NavGrid::Recompute() {
    m_blocked = m_base;
    std::fill(m_cost.begin(), m_cost.end(), 1.0f);
    auto each = [&](const Vec3& mn, const Vec3& mx, auto fn) {
        int x0, z0, x1, z1;
        WorldToCell(mn, x0, z0);
        WorldToCell(mx, x1, z1);
        for (int z = std::max(z0, 0); z <= std::min(z1, m_h - 1); ++z)
            for (int x = std::max(x0, 0); x <= std::min(x1, m_w - 1); ++x) fn((size_t)z * m_w + x);
    };
    for (const auto& r : m_regions)
        each(r.min, r.max, [&](size_t i) { if (r.blocked) m_blocked[i] = 1; else m_cost[i] = std::max(m_cost[i], r.cost); });
    for (const auto& o : m_obstacles) each(o.min, o.max, [&](size_t i) { m_blocked[i] = 1; });
}

int NavGrid::AddRegion(const std::string& name, const Vec3& mn, const Vec3& mx, float cost, bool blocked) {
    NavRegion r;
    r.id = m_nextId++;
    r.name = name;
    r.min = Vec3(std::min(mn.x, mx.x), std::min(mn.y, mx.y), std::min(mn.z, mx.z));
    r.max = Vec3(std::max(mn.x, mx.x), std::max(mn.y, mx.y), std::max(mn.z, mx.z));
    r.cost = std::max(cost, 1.0f);
    r.blocked = blocked;
    m_regions.push_back(r);
    Recompute();
    return r.id;
}

bool NavGrid::RemoveRegion(int id) {
    for (size_t i = 0; i < m_regions.size(); ++i)
        if (m_regions[i].id == id) { m_regions.erase(m_regions.begin() + i); Recompute(); return true; }
    return false;
}

int NavGrid::AddObstacle(const Vec3& mn, const Vec3& mx) {
    NavObstacle o;
    o.id = m_nextId++;
    o.min = Vec3(std::min(mn.x, mx.x), std::min(mn.y, mx.y), std::min(mn.z, mx.z));
    o.max = Vec3(std::max(mn.x, mx.x), std::max(mn.y, mx.y), std::max(mn.z, mx.z));
    m_obstacles.push_back(o);
    Recompute();
    return o.id;
}

bool NavGrid::RemoveObstacle(int id) {
    for (size_t i = 0; i < m_obstacles.size(); ++i)
        if (m_obstacles[i].id == id) { m_obstacles.erase(m_obstacles.begin() + i); Recompute(); return true; }
    return false;
}

void NavGrid::ClearDynamic() {
    m_regions.clear();
    m_obstacles.clear();
    Recompute();
}

bool NavGrid::HasLineOfSight(const Vec3& a, const Vec3& b) const {
    if (!Valid()) return false;
    float dx = b.x - a.x, dz = b.z - a.z;
    float len = std::sqrt(dx * dx + dz * dz);
    int steps = std::max(1, (int)std::ceil(len / (m_cell * 0.25f)));
    int px = 0, pz = 0;
    for (int i = 0; i <= steps; ++i) {
        float t = (float)i / steps;
        int x, z;
        WorldToCell(Vec3(a.x + dx * t, 0, a.z + dz * t), x, z);
        if (Blocked(x, z)) return false;
        // Diagonal step between two cells must not squeeze through a blocked corner.
        if (i > 0 && x != px && z != pz && (Blocked(px, z) || Blocked(x, pz))) return false;
        px = x; pz = z;
    }
    return true;
}

std::vector<Vec3> NavGrid::SmoothPath(const Vec3& start, const std::vector<Vec3>& path) const {
    if (path.size() < 2) return path;
    std::vector<Vec3> out;
    Vec3 anchor = start;
    size_t i = 0;
    while (i < path.size()) {
        size_t far_ = i;
        for (size_t j = path.size() - 1; j > i; --j)
            if (HasLineOfSight(anchor, path[j])) { far_ = j; break; }
        out.push_back(path[far_]);
        anchor = path[far_];
        i = far_ + 1;
    }
    return out;
}

std::vector<NavRect> NavGrid::BuildMesh() const {
    std::vector<NavRect> out;
    std::vector<uint8_t> used(m_blocked.size(), 0);
    for (int z = 0; z < m_h; ++z)
        for (int x = 0; x < m_w; ++x) {
            size_t i = (size_t)z * m_w + x;
            if (m_blocked[i] || used[i]) continue;
            auto free = [&](int cx, int cz) { return InBounds(cx, cz) && !m_blocked[(size_t)cz * m_w + cx] && !used[(size_t)cz * m_w + cx]; };
            int w = 1;
            while (free(x + w, z)) ++w;
            int h = 1;
            for (;; ++h) {
                bool ok = true;
                for (int k = 0; k < w && ok; ++k) ok = free(x + k, z + h);
                if (!ok) break;
            }
            for (int dz = 0; dz < h; ++dz)
                for (int dx = 0; dx < w; ++dx) used[(size_t)(z + dz) * m_w + x + dx] = 1;
            out.push_back({x, z, w, h});
        }
    return out;
}

float NavGrid::PathCost(const Vec3& start, const std::vector<Vec3>& path) const {
    float c = 0;
    Vec3 prev = start;
    for (const auto& p : path) {
        float dx = p.x - prev.x, dz = p.z - prev.z;
        int x, z;
        WorldToCell(p, x, z);
        c += std::sqrt(dx * dx + dz * dz) / m_cell * Cost(x, z);
        prev = p;
    }
    return c;
}

void NavGrid::WorldToCell(const Vec3& p, int& x, int& z) const {
    x = (int)std::floor((p.x - m_origin.x) / m_cell);
    z = (int)std::floor((p.z - m_origin.z) / m_cell);
}

Vec3 NavGrid::CellCenter(int x, int z, float y) const {
    return Vec3(m_origin.x + (x + 0.5f) * m_cell, y, m_origin.z + (z + 0.5f) * m_cell);
}

void NavGrid::BlockBox(const Vec3& mn, const Vec3& mx) {
    MarkBase(mn, mx);
    Recompute();
}

void NavGrid::MarkBase(const Vec3& mn, const Vec3& mx) {
    int x0, z0, x1, z1;
    WorldToCell(mn, x0, z0);
    WorldToCell(mx, x1, z1);
    for (int z = std::max(z0, 0); z <= std::min(z1, m_h - 1); ++z)
        for (int x = std::max(x0, 0); x <= std::min(x1, m_w - 1); ++x) m_base[(size_t)z * m_w + x] = 1;
}

void NavGrid::BuildFromScene(const Scene& scene, float floorY, float stepHeight, float agentHeight) {
    std::fill(m_base.begin(), m_base.end(), (uint8_t)0);
    for (auto& up : scene.Objects()) {
        const GameObject& o = *up;
        if (!o.ActiveInHierarchy() || !PhysicsWorld::HasCollider(o)) continue;
        if (auto* rb = o.Get<Rigidbody>(); rb && !rb->isStatic) continue;
        AABB b = PhysicsWorld::ColliderBounds(o);
        if (b.min.x > b.max.x) continue;
        if (b.max.y < floorY + stepHeight || b.min.y > floorY + agentHeight) continue;
        MarkBase(b.min, b.max);
    }
    Recompute();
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
            float ng = g[cur] + (k >= 4 ? 1.41421356f : 1.0f) * m_cost[ni];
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
