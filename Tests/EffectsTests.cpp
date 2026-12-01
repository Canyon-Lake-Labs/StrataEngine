// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Scene/Scene.h"

using namespace strata;

TEST(particles_burst_spawns_and_expires) {
    ParticleEmitter pe;
    pe.lifetime = 1.0f;
    pe.maxParticles = 100;
    pe.Burst(10, Vec3(), Quat());
    CHECK(pe.particles.size() == 10);
    pe.Update(0.5f, Vec3(), Quat());
    CHECK(pe.particles.size() == 10);
    pe.Update(0.8f, Vec3(), Quat());   // life is jittered to 0.8-1.2s
    CHECK(pe.particles.empty());
}

TEST(particles_respect_max_and_are_deterministic) {
    ParticleEmitter a, b;
    a.maxParticles = b.maxParticles = 5;
    a.Burst(50, Vec3(), Quat());
    b.Burst(50, Vec3(), Quat());
    CHECK(a.particles.size() == 5);
    for (size_t i = 0; i < 5; i++) CHECK_NEAR(a.particles[i].vel.x, b.particles[i].vel.x, 1e-6f);
}

TEST(particles_emit_at_rate_while_playing) {
    ParticleEmitter pe;
    pe.rate = 20; pe.lifetime = 10; pe.maxParticles = 1000; pe.loop = true;
    pe.Update(1.0f, Vec3(), Quat());
    CHECK(pe.particles.empty());          // not playing
    pe.Play();
    for (int i = 0; i < 10; i++) pe.Update(0.1f, Vec3(), Quat());
    CHECK(pe.particles.size() >= 18 && pe.particles.size() <= 22);
}

TEST(animator_evaluate_interpolates) {
    Animator an;
    an.keys = {{0, Vec3(0, 0, 0), Vec3(), Vec3(1, 1, 1)}, {2, Vec3(4, 0, 0), Vec3(0, 90, 0), Vec3(1, 1, 1)}};
    Vec3 p, e, s;
    CHECK(an.Evaluate(1.0f, p, e, s));
    CHECK_NEAR(p.x, 2.0f, 1e-4f);
    CHECK_NEAR(e.y, 45.0f, 1e-3f);
    Animator none;
    CHECK(!none.Evaluate(0, p, e, s));
}

TEST(animator_loop_and_pingpong) {
    Animator an;
    an.keys = {{0, Vec3(), Vec3(), Vec3(1, 1, 1)}, {1, Vec3(1, 0, 0), Vec3(), Vec3(1, 1, 1)}};
    an.Play();
    an.Advance(1.25f);
    CHECK_NEAR(an.time, 0.25f, 1e-4f);    // looped
    Animator pp = an;
    pp.pingPong = true; pp.Rewind(); pp.Play();
    pp.Advance(1.25f);
    CHECK_NEAR(pp.time, 0.75f, 1e-4f);    // bounced back
    Animator once = an;
    once.loop = false; once.Rewind(); once.Play();
    once.Advance(5.0f);
    CHECK_NEAR(once.time, 1.0f, 1e-4f);
    CHECK(!once.playing);
}

#include "AI/Navigation.h"

TEST(nav_path_goes_around_a_wall) {
    NavGrid g(Vec3(0, 0, 0), 1.0f, 10, 10);
    for (int z = 0; z < 8; ++z) g.SetBlocked(5, z, true);       // wall with a gap at z=8,9
    auto path = g.FindPath(Vec3(1.5f, 0, 1.5f), Vec3(8.5f, 0, 1.5f));
    CHECK(!path.empty());
    CHECK_NEAR(path.back().x, 8.5f, 1e-4f);
    bool crossedGap = false;
    for (auto& p : path) {
        int cx, cz; g.WorldToCell(p, cx, cz);
        CHECK(!g.Blocked(cx, cz));
        if (cx == 5 && cz >= 8) crossedGap = true;
    }
    CHECK(crossedGap);
}

TEST(nav_unreachable_returns_empty) {
    NavGrid g(Vec3(0, 0, 0), 1.0f, 10, 10);
    for (int z = 0; z < 10; ++z) g.SetBlocked(5, z, true);
    CHECK(g.FindPath(Vec3(1.5f, 0, 1.5f), Vec3(8.5f, 0, 1.5f)).empty());
}

TEST(nav_build_from_scene_blocks_static_colliders) {
    Scene s;
    auto* wall = s.CreatePrimitive("cube", "Wall");
    wall->transform.position = Vec3(5.5f, 1, 5.5f);
    wall->transform.scale = Vec3(1, 2, 1);
    wall->Add<BoxCollider>();
    NavGrid g(Vec3(0, 0, 0), 1.0f, 10, 10);
    g.BuildFromScene(s, 0, 0.3f, 1.8f);
    CHECK(g.Blocked(5, 5));
    CHECK(!g.Blocked(2, 2));
}
