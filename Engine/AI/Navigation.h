// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once
#include "Core/Math.h"
#include <cstdint>
#include <vector>

namespace strata {

class Scene;

// Uniform XZ grid used for A* path finding. Cells are blocked by static colliders
// that intrude into the agent's vertical band above the floor.
class NavGrid {
public:
    NavGrid() = default;
    NavGrid(const Vec3& origin, float cell, int w, int h) { Init(origin, cell, w, h); }

    void Init(const Vec3& origin, float cell, int w, int h);
    bool Valid() const { return m_w > 0 && m_h > 0; }
    int Width() const { return m_w; }
    int Height() const { return m_h; }
    float CellSize() const { return m_cell; }

    bool InBounds(int x, int z) const { return x >= 0 && z >= 0 && x < m_w && z < m_h; }
    bool Blocked(int x, int z) const { return !InBounds(x, z) || m_blocked[(size_t)z * m_w + x] != 0; }
    void SetBlocked(int x, int z, bool b) { if (InBounds(x, z)) m_blocked[(size_t)z * m_w + x] = b; }
    // Marks every cell overlapped by the XZ footprint of [mn, mx].
    void BlockBox(const Vec3& mn, const Vec3& mx);

    void WorldToCell(const Vec3& p, int& x, int& z) const;
    Vec3 CellCenter(int x, int z, float y) const;

    // Fills the grid from the scene's colliders. Rigidbodies that can move are ignored.
    // A collider blocks when its Y range overlaps [floorY + stepHeight, floorY + agentHeight].
    void BuildFromScene(const Scene& scene, float floorY, float stepHeight, float agentHeight);

    // 8-connected A* without corner cutting. Returns world-space waypoints (start excluded,
    // end included); empty when unreachable. Blocked start/goal cells snap to the nearest free neighbour.
    std::vector<Vec3> FindPath(const Vec3& from, const Vec3& to) const;

private:
    bool NearestFree(int& x, int& z) const;

    Vec3 m_origin;
    float m_cell = 1.0f;
    int m_w = 0, m_h = 0;
    std::vector<uint8_t> m_blocked;
};

}  // namespace strata
