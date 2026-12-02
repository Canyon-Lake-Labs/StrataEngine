// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once
#include "Core/Math.h"
#include <cstdint>
#include <string>
#include <vector>

namespace strata {

class Scene;

// Box region in world space. Blocked regions are impassable; others multiply the step cost (>= 1).
struct NavRegion { int id = 0; std::string name; Vec3 min, max; float cost = 1.0f; bool blocked = false; };
// Dynamic obstacle: blocks every cell its XZ footprint touches until removed.
struct NavObstacle { int id = 0; Vec3 min, max; };
// Axis-aligned run of free cells (cell units) produced by BuildMesh().
struct NavRect { int x = 0, z = 0, w = 0, h = 0; };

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
    void SetBlocked(int x, int z, bool b);
    float Cost(int x, int z) const { return InBounds(x, z) ? m_cost[(size_t)z * m_w + x] : 1.0f; }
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

    // Regions and obstacles. Each returns an id; the effective grid is recomputed immediately.
    int AddRegion(const std::string& name, const Vec3& mn, const Vec3& mx, float cost, bool blocked);
    bool RemoveRegion(int id);
    int AddObstacle(const Vec3& mn, const Vec3& mx);
    bool RemoveObstacle(int id);
    void ClearDynamic();
    const std::vector<NavRegion>& Regions() const { return m_regions; }
    const std::vector<NavObstacle>& Obstacles() const { return m_obstacles; }

    // True when the straight XZ segment crosses only free cells.
    bool HasLineOfSight(const Vec3& a, const Vec3& b) const;
    // String-pulls a path from FindPath (start = the original start point) into fewer waypoints.
    std::vector<Vec3> SmoothPath(const Vec3& start, const std::vector<Vec3>& path) const;
    // Greedy merge of free cells into rectangles: a compact "navmesh" of the walkable area.
    std::vector<NavRect> BuildMesh() const;
    // Total step-cost of a path from FindPath (for debugging); 0 when empty.
    float PathCost(const Vec3& start, const std::vector<Vec3>& path) const;

private:
    void Recompute();
    void MarkBase(const Vec3& mn, const Vec3& mx);
    bool NearestFree(int& x, int& z) const;

    Vec3 m_origin;
    float m_cell = 1.0f;
    int m_w = 0, m_h = 0;
    std::vector<uint8_t> m_base;      // scene + manual blocking
    std::vector<uint8_t> m_blocked;   // effective: base + obstacles + blocked regions
    std::vector<float> m_cost;        // effective per-cell cost multiplier
    std::vector<NavRegion> m_regions;
    std::vector<NavObstacle> m_obstacles;
    int m_nextId = 1;
};

}  // namespace strata
