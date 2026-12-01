// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Physics/Physics.h"

using namespace strata;

static GameObject* MakeBall(Scene& s, Vec3 pos, bool stat = false) {
    auto* o = s.CreatePrimitive("sphere", "Ball");
    o->transform.position = pos;
    auto* rb = o->Add<Rigidbody>();
    rb->isStatic = stat;
    return o;
}

TEST(physics_gravity_and_floor) {
    Scene s;
    s.settings.floorEnabled = true;
    auto* ball = MakeBall(s, Vec3(0, 5, 0));
    PhysicsWorld w;
    for (int i = 0; i < 600; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(ball->transform.position.y, 0.5, 0.02);   // rests on floor at y=0, radius 0.5
    CHECK(std::fabs(ball->Get<Rigidbody>()->velocity.y) < 0.2);
}

TEST(physics_static_does_not_move) {
    Scene s;
    auto* ball = MakeBall(s, Vec3(0, 5, 0), true);
    PhysicsWorld w;
    for (int i = 0; i < 60; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(ball->transform.position.y, 5, 1e-6);
}

TEST(physics_box_stack_lands_on_box) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* ground = s.CreatePrimitive("cube", "Ground");
    ground->transform.scale = Vec3(10, 1, 10);
    ground->Add<Rigidbody>()->isStatic = true;
    auto* box = s.CreatePrimitive("cube", "Box");
    box->transform.position = Vec3(0, 4, 0);
    box->Add<Rigidbody>();
    PhysicsWorld w;
    for (int i = 0; i < 600; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(box->transform.position.y, 1.0, 0.03);   // ground top 0.5 + half 0.5
}

TEST(physics_deterministic) {
    auto run = [] {
        Scene s;
        for (int i = 0; i < 5; ++i) MakeBall(s, Vec3(0.2f * i, 2.0f + i, 0.1f * i));
        PhysicsWorld w;
        for (int i = 0; i < 300; ++i) w.Step(s, s.settings.fixedTimestep);
        double sum = 0;
        for (auto& o : s.Objects()) sum += o->transform.position.x * 3 + o->transform.position.y * 7 + o->transform.position.z * 11;
        return sum;
    };
    CHECK(run() == run());
}

TEST(physics_layer_mask_ignores) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* a = MakeBall(s, Vec3(0, 3, 0));
    auto* b = MakeBall(s, Vec3(0, 0, 0), true);
    a->layer = 1; b->layer = 2;
    a->Get<Rigidbody>()->collisionMask = ~(1u << 2);   // a ignores layer 2
    PhysicsWorld w;
    for (int i = 0; i < 120; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK(a->transform.position.y < -1.0);   // fell through b
}

TEST(physics_trigger_event_no_push) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* a = MakeBall(s, Vec3(0, 2, 0));
    auto* t = s.CreatePrimitive("cube", "Zone");
    t->Get<BoxCollider>()->isTrigger = true;
    t->Add<Rigidbody>()->isStatic = true;
    t->transform.scale = Vec3(4, 1, 4);
    int events = 0;
    PhysicsWorld w;
    w.SetCallback([&](const CollisionEvent& e) { if (e.trigger) ++events; });
    for (int i = 0; i < 120; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK(events == 1);
    CHECK(a->transform.position.y < -2.0);
}

TEST(physics_mesh_collider_bounds_and_raycast) {
    Scene s;
    auto* box = s.CreateObject("Mesh Box");
    box->transform.position = Vec3(0, 1, -5);
    box->Add<MeshCollider>()->meshPath = "builtin:cube";
    PhysicsWorld w;
    AABB b = PhysicsWorld::ColliderBounds(*box);
    CHECK(b.Valid());
    CHECK(PhysicsWorld::HasCollider(*box));
    RaycastHit hit;
    CHECK(w.Raycast(s, Ray{Vec3(0, 1, 0), Vec3(0, 0, -1)}, 20, hit));
    CHECK(hit.object == box);
}

TEST(physics_angular_tilt_and_lock) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* box = s.CreatePrimitive("cube", "TiltBox");
    auto* rb = box->Add<Rigidbody>();
    rb->angularDrag = 0.0f;
    rb->angularVelocity = Vec3(0, 90, 0);
    PhysicsWorld w;
    for (int i = 0; i < 60; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(box->transform.euler.y, 90.0, 0.1);

    rb->lockRotation = true;
    rb->angularVelocity = Vec3(0, 90, 0);
    for (int i = 0; i < 60; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(box->transform.euler.y, 90.0, 0.1);
}

TEST(physics_raycast) {
    Scene s;
    auto* b = s.CreatePrimitive("cube", "Target");
    b->transform.position = Vec3(0, 0, -5);
    PhysicsWorld w;
    RaycastHit hit;
    CHECK(w.Raycast(s, Ray{Vec3(0, 0, 0), Vec3(0, 0, -1)}, 100, hit));
    CHECK(hit.object == b);
    CHECK_NEAR(hit.distance, 4.5, 1e-4);
}

static GameObject* MakePlatform(Scene& s) {
    auto* plat = s.CreatePrimitive("cube", "Platform");
    plat->transform.scale = Vec3(4, 1, 4);   // top at y = 0.5, edge at x = 2
    plat->Add<Rigidbody>()->isStatic = true;
    return plat;
}

TEST(physics_edge_tipping_off_platform) {
    Scene s;
    s.settings.floorEnabled = false;
    MakePlatform(s);
    auto* cube = s.CreatePrimitive("cube", "Cube");
    cube->transform.position = Vec3(2.2f, 1.0f, 0);   // center 0.2 past the edge
    cube->Add<Rigidbody>();
    PhysicsWorld w;
    float maxTilt = 0;
    for (int i = 0; i < 300; ++i) {
        w.Step(s, s.settings.fixedTimestep);
        maxTilt = std::max(maxTilt, std::fabs(cube->transform.euler.z));
    }
    CHECK(maxTilt > 5.0f);                       // it tipped about the edge
    CHECK(cube->transform.position.x > 2.5f);    // and left the platform
    CHECK(cube->transform.position.y < 0.5f);    // falling past the top surface
}

TEST(physics_centered_cube_stays_stable) {
    Scene s;
    s.settings.floorEnabled = false;
    MakePlatform(s);
    auto* cube = s.CreatePrimitive("cube", "Cube");
    cube->transform.position = Vec3(1.0f, 1.0f, 0.5f);
    cube->Add<Rigidbody>();
    auto* top = s.CreatePrimitive("cube", "Top");   // stacked box, centered on the cube
    top->transform.position = Vec3(1.0f, 2.0f, 0.5f);
    top->Add<Rigidbody>();
    PhysicsWorld w;
    for (int i = 0; i < 300; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(cube->transform.position.x, 1.0, 0.01);
    CHECK_NEAR(cube->transform.position.y, 1.0, 0.03);
    CHECK_NEAR(cube->transform.euler.z, 0.0, 0.01);
    CHECK_NEAR(cube->transform.euler.x, 0.0, 0.01);
    CHECK_NEAR(top->transform.position.y, 2.0, 0.05);
    CHECK_NEAR(top->transform.euler.z, 0.0, 0.01);
}

TEST(physics_edge_tipping_skips_locked_rotation) {
    Scene s;
    s.settings.floorEnabled = false;
    MakePlatform(s);
    auto* cube = s.CreatePrimitive("cube", "Cube");
    cube->transform.position = Vec3(2.2f, 1.0f, 0);
    cube->Add<Rigidbody>()->lockRotation = true;
    PhysicsWorld w;
    for (int i = 0; i < 120; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(cube->transform.euler.z, 0.0, 1e-6);
    CHECK_NEAR(cube->transform.position.x, 2.2, 0.01);
}
