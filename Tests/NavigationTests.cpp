// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "AI/Navigation.h"

using namespace strata;

static Vec3 P(float x, float z) { return Vec3(x, 0, z); }

TEST(navmesh_blocked_region_blocks_cells) {
    NavGrid g(Vec3(0, 0, 0), 1.0f, 10, 10);
    int id = g.AddRegion("lava", Vec3(4, -1, 0), Vec3(6, 1, 10), 1.0f, true);
    CHECK(id > 0);
    CHECK(g.Blocked(4, 3));
    CHECK(g.Blocked(5, 3));
    CHECK(!g.Blocked(3, 3));
    CHECK(g.FindPath(P(1.5f, 1.5f), P(8.5f, 1.5f)).empty());
    CHECK(g.RemoveRegion(id));
    CHECK(!g.Blocked(5, 3));
    CHECK(!g.RemoveRegion(id));
}

TEST(navmesh_cost_region_reroutes) {
    NavGrid g(Vec3(0, 0, 0), 1.0f, 10, 10);
    g.AddRegion("mud", Vec3(4, -1, 2), Vec3(6, 1, 8), 20.0f, false);
    CHECK_NEAR(g.Cost(4, 4), 20.0f, 1e-4f);
    auto path = g.FindPath(P(1.5f, 4.5f), P(8.5f, 4.5f));
    CHECK(!path.empty());
    for (auto& p : path) {
        int cx, cz; g.WorldToCell(p, cx, cz);
        CHECK(!(cx >= 4 && cx <= 5 && cz >= 2 && cz <= 7));   // detours around the mud
    }
}

TEST(navmesh_obstacles_add_and_remove) {
    NavGrid g(Vec3(0, 0, 0), 1.0f, 10, 10);
    g.SetBlocked(0, 0, true);                                  // base block must survive obstacle churn
    int id = g.AddObstacle(Vec3(5, -1, 0), Vec3(6, 1, 10));
    CHECK(g.Blocked(5, 5));
    CHECK(g.FindPath(P(1.5f, 5.5f), P(8.5f, 5.5f)).empty());
    CHECK(g.RemoveObstacle(id));
    CHECK(!g.Blocked(5, 5));
    CHECK(g.Blocked(0, 0));
    CHECK(!g.FindPath(P(1.5f, 5.5f), P(8.5f, 5.5f)).empty());
}

TEST(navmesh_line_of_sight_and_smoothing) {
    NavGrid g(Vec3(0, 0, 0), 1.0f, 10, 10);
    for (int z = 0; z < 8; ++z) g.SetBlocked(5, z, true);
    CHECK(!g.HasLineOfSight(P(1.5f, 1.5f), P(8.5f, 1.5f)));
    CHECK(g.HasLineOfSight(P(1.5f, 9.5f), P(8.5f, 9.5f)));
    Vec3 s = P(1.5f, 1.5f);
    auto raw = g.FindPath(s, P(8.5f, 1.5f));
    auto smooth = g.SmoothPath(s, raw);
    CHECK(!smooth.empty());
    CHECK(smooth.size() <= raw.size());
    CHECK_NEAR(smooth.back().x, raw.back().x, 1e-4f);
    // every smoothed segment is walkable
    Vec3 prev = s;
    for (auto& p : smooth) { CHECK(g.HasLineOfSight(prev, p)); prev = p; }
}

TEST(navmesh_mesh_rects_cover_free_cells) {
    NavGrid g(Vec3(0, 0, 0), 1.0f, 8, 8);
    for (int z = 2; z < 5; ++z) g.SetBlocked(3, z, true);
    auto rects = g.BuildMesh();
    std::vector<int> cover(64, 0);
    for (auto& r : rects)
        for (int z = r.z; z < r.z + r.h; ++z)
            for (int x = r.x; x < r.x + r.w; ++x) cover[z * 8 + x]++;
    for (int z = 0; z < 8; ++z)
        for (int x = 0; x < 8; ++x) CHECK(cover[z * 8 + x] == (g.Blocked(x, z) ? 0 : 1));
    CHECK(rects.size() < 64);
}
