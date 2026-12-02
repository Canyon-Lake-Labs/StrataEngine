// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Physics/Physics.h"
#include "Physics/PhysicsTools.h"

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

// The shooter's own body (and its children) can be skipped, so a ray cast from inside it
// reaches what is in front.
TEST(physics_raycast_ignore) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* body = s.CreatePrimitive("cube", "Shooter");
    auto* arm = s.CreatePrimitive("cube", "Arm", body);
    arm->transform.position = Vec3(0, 0, -0.8f);
    auto* target = s.CreatePrimitive("cube", "Target");
    target->transform.position = Vec3(0, 0, -6);
    PhysicsWorld w;
    RaycastHit hit;
    Ray ray{Vec3(0, 0, 0), Vec3(0, 0, -1)};
    CHECK(w.Raycast(s, ray, 100, hit));
    CHECK(hit.object == body || hit.object == arm);
    CHECK(w.Raycast(s, ray, 100, hit, body));
    CHECK(hit.object == target);
    CHECK_NEAR(hit.distance, 5.5, 1e-4);
    CHECK(!w.Raycast(s, ray, 3, hit, body));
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

// ---------------------------------------------------------------------------
// Rigid body solver tests
// ---------------------------------------------------------------------------
static GameObject* MakeBox(Scene& s, Vec3 pos, Vec3 scale = Vec3(1, 1, 1), Vec3 euler = Vec3()) {
    auto* o = s.CreatePrimitive("cube", "Box");
    o->transform.position = pos;
    o->transform.scale = scale;
    o->transform.euler = euler;
    o->Add<Rigidbody>();
    return o;
}

static void Run(PhysicsWorld& w, Scene& s, int steps) {
    for (int i = 0; i < steps; ++i) w.Step(s, s.settings.fixedTimestep);
}

TEST(physics_rotated_box_lands_flat_on_floor) {
    Scene s;
    s.settings.floorEnabled = true;
    auto* b = MakeBox(s, Vec3(0, 3, 0), Vec3(1, 1, 1), Vec3(20, 30, 15));
    PhysicsWorld w;
    Run(w, s, 600);
    Quat q = b->transform.WorldRotation();
    CHECK_NEAR((q * Vec3(0, 1, 0)).y, 1.0, 0.01);          // came to rest on a face
    CHECK_NEAR(b->transform.position.y, 0.5, 0.03);
    CHECK(PhysicsWorld::ColliderBounds(*b).Valid());
}

TEST(physics_oriented_box_uses_rotation) {
    // A box yawed 45 degrees has a wider footprint, so a sphere that would clear
    // an axis-aligned box still touches the rotated corner.
    Scene s;
    s.settings.floorEnabled = false;
    auto* plat = MakeBox(s, Vec3(0, 0, 0), Vec3(2, 1, 2), Vec3(0, 45, 0));
    plat->Get<Rigidbody>()->isStatic = true;
    auto* ball = MakeBall(s, Vec3(1.2f, 1.2f, 0));   // over the rotated corner (reach ~1.41)
    PhysicsWorld w;
    Run(w, s, 120);
    CHECK(ball->transform.position.y > 0.9f);          // supported by the rotated corner region
    auto* ball2 = MakeBall(s, Vec3(1.2f, 1.2f, 1.2f));   // beyond the diamond edge
    ball2->Get<Rigidbody>()->useGravity = true;
    Run(w, s, 120);
    CHECK(ball2->transform.position.y < 0.0f);
}

TEST(physics_stack_of_boxes_is_stable_and_sleeps) {
    Scene s;
    s.settings.floorEnabled = true;
    std::vector<GameObject*> boxes;
    for (int i = 0; i < 5; ++i) boxes.push_back(MakeBox(s, Vec3(0, 0.5f + i * 1.0f, 0)));
    PhysicsWorld w;
    Run(w, s, 600);
    for (int i = 0; i < 5; ++i) {
        CHECK_NEAR(boxes[i]->transform.position.y, 0.5 + i, 0.06);
        CHECK(std::fabs(boxes[i]->transform.position.x) < 0.05f);
        CHECK(std::fabs(boxes[i]->transform.position.z) < 0.05f);
    }
    CHECK(w.Stats().sleeping == 5);
}

TEST(physics_offset_stack_does_not_explode) {
    Scene s;
    s.settings.floorEnabled = true;
    auto* a = MakeBox(s, Vec3(0, 0.5f, 0));
    auto* b = MakeBox(s, Vec3(0.3f, 1.6f, 0.1f), Vec3(1, 1, 1), Vec3(0, 20, 0));
    PhysicsWorld w;
    Run(w, s, 600);
    CHECK(std::isfinite(a->transform.position.y) && std::isfinite(b->transform.position.y));
    CHECK_NEAR(b->transform.position.y, 1.5, 0.1);
}

TEST(physics_friction_slows_sliding_box) {
    auto slide = [](float mu) {
        Scene s;
        s.settings.floorEnabled = true;
        s.settings.floorFriction = mu;
        auto* b = MakeBox(s, Vec3(0, 0.5f, 0));
        b->Get<Rigidbody>()->friction = mu;
        b->Get<Rigidbody>()->velocity = Vec3(5, 0, 0);
        PhysicsWorld w;
        Run(w, s, 120);
        return b->transform.position.x;
    };
    float slippery = slide(0.05f), grippy = slide(0.8f);
    CHECK(grippy < slippery - 1.0f);
    CHECK(grippy > 0.3f);
}

TEST(physics_sphere_rests_on_box_top) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* ground = MakeBox(s, Vec3(0, 0, 0), Vec3(6, 1, 6));
    ground->Get<Rigidbody>()->isStatic = true;
    auto* ball = MakeBall(s, Vec3(0.5f, 3, 0.2f));
    PhysicsWorld w;
    Run(w, s, 600);
    CHECK_NEAR(ball->transform.position.y, 1.0, 0.03);   // top 0.5 + radius 0.5
}

TEST(physics_box_edge_overhang_tips_with_real_torque) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* plat = MakeBox(s, Vec3(0, 0, 0), Vec3(4, 1, 4));
    plat->Get<Rigidbody>()->isStatic = true;
    auto* cube = MakeBox(s, Vec3(2.4f, 0.99f, 0));
    PhysicsWorld w;
    float maxTilt = 0;
    for (int i = 0; i < 240; ++i) {
        w.Step(s, s.settings.fixedTimestep);
        maxTilt = std::max(maxTilt, std::fabs(cube->transform.euler.z));
    }
    CHECK(maxTilt > 20.0f);
    CHECK(cube->transform.position.y < 0.0f);
    // A cube whose center is supported stays level.
    auto* ok = MakeBox(s, Vec3(1.5f, 1.0f, 3.0f - 3.0f));
    Run(w, s, 120);
    CHECK_NEAR(ok->transform.euler.z, 0.0, 0.1);
}

TEST(physics_lock_rotation_keeps_upright_on_collision) {
    Scene s;
    s.settings.floorEnabled = true;
    auto* p = MakeBox(s, Vec3(0, 0.5f, 0));
    p->Get<Rigidbody>()->lockRotation = true;
    auto* hit = MakeBox(s, Vec3(-3, 0.9f, 0));
    hit->Get<Rigidbody>()->velocity = Vec3(8, 0, 0);
    PhysicsWorld w;
    Run(w, s, 180);
    CHECK_NEAR(p->transform.euler.x, 0.0, 1e-4);
    CHECK_NEAR(p->transform.euler.z, 0.0, 1e-4);
    CHECK(p->transform.position.x > 0.2f);   // was pushed
}

TEST(physics_raycast_oriented_box_and_sphere) {
    Scene s;
    auto* b = s.CreatePrimitive("cube", "Rot");
    b->transform.position = Vec3(0, 0, -5);
    b->transform.euler = Vec3(0, 45, 0);
    PhysicsWorld w;
    RaycastHit hit;
    CHECK(w.Raycast(s, Ray{Vec3(0, 0, 0), Vec3(0, 0, -1)}, 100, hit));
    CHECK_NEAR(hit.distance, 5.0 - std::sqrt(0.5), 1e-3);   // diamond corner, not the AABB face
    // Passes the diamond's corner region that the AABB would still catch.
    CHECK(!w.Raycast(s, Ray{Vec3(0.8f, 0, 0), Vec3(0, 0, -1)}, 100, hit) || hit.object != b || hit.distance > 5.0f);
    Scene s2;
    auto* sp = s2.CreatePrimitive("sphere", "Ball");
    sp->transform.position = Vec3(0, 0, -5);
    CHECK(w.Raycast(s2, Ray{Vec3(0, 0, 0), Vec3(0, 0, -1)}, 100, hit));
    CHECK_NEAR(hit.distance, 4.5, 1e-3);
    CHECK(!w.Raycast(s2, Ray{Vec3(0.49f, 0.49f, 0), Vec3(0, 0, -1)}, 100, hit));   // inside the bounds box, outside the sphere
}

TEST(physics_sleep_and_wake) {
    Scene s;
    s.settings.floorEnabled = true;
    auto* b = MakeBox(s, Vec3(0, 0.5f, 0));
    PhysicsWorld w;
    Run(w, s, 120);
    CHECK(w.Stats().sleeping == 1);
    b->Get<Rigidbody>()->velocity = Vec3(0, 6, 0);   // a script launches it
    Run(w, s, 10);
    CHECK(b->transform.position.y > 1.0f);
    CHECK(w.Stats().sleeping == 0);
}

TEST(physics_invalid_inputs_are_safe) {
    Scene s;
    s.settings.floorEnabled = true;
    auto* a = MakeBox(s, Vec3(0, 2, 0), Vec3(0, 1, 1));   // degenerate: zero-width box
    auto* b = MakeBox(s, Vec3(1, 2, 0));
    b->Get<Rigidbody>()->velocity = Vec3(std::nanf(""), 0, 0);
    auto* c = MakeBox(s, Vec3(3, 2, 0));
    c->Get<Rigidbody>()->mass = 0.0f;                      // treated as immovable
    PhysicsWorld w;
    Run(w, s, 300);
    CHECK(std::isfinite(b->transform.position.x) && std::isfinite(b->transform.position.y));
    CHECK_NEAR(a->transform.position.y, 2.0, 1e-6);       // skipped body is untouched
    CHECK_NEAR(c->transform.position.y, 2.0, 1e-6);
    w.Reset();
}

TEST(physics_ball_joint_to_world_swings_on_a_rope) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* ball = MakeBall(s, Vec3(2, 5, 0));
    auto* j = ball->Add<Joint>();
    j->jointType = JointType::Ball;
    j->anchor = Vec3(-2, 0, 0);            // pivot 2m to the left of the ball, at the same height
    PhysicsWorld w;
    float minDist = 1e9f, maxDist = 0;
    for (int i = 0; i < 300; ++i) {
        w.Step(s, s.settings.fixedTimestep);
        float d = Length(ball->transform.position - Vec3(0, 5, 0));
        minDist = std::min(minDist, d); maxDist = std::max(maxDist, d);
    }
    CHECK(maxDist < 2.15f);                 // never stretches away from the pivot
    CHECK(minDist > 1.85f);
    CHECK(ball->transform.position.y < 5.0f); // it did fall/swing under gravity
}

TEST(physics_hinge_limits_stop_a_door) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* frame = s.CreatePrimitive("cube", "Frame");
    frame->transform.position = Vec3(0, 5, 0);
    frame->Add<Rigidbody>()->isStatic = true;
    auto* door = s.CreatePrimitive("cube", "Door");
    door->transform.position = Vec3(1.5f, 5, 0);
    door->transform.scale = Vec3(2, 1, 0.1f);
    door->Add<Rigidbody>();
    auto* j = door->Add<Joint>();
    j->jointType = JointType::Hinge;
    j->connected = "Frame";
    j->anchor = Vec3(-0.5f, 0, 0);          // door-local hinge edge
    j->axis = Vec3(0, 1, 0);
    j->useLimits = true; j->minAngle = -30; j->maxAngle = 30;
    PhysicsWorld w;
    door->Get<Rigidbody>()->angularVelocity = Vec3(0, 400, 0);   // spin it hard about the axis
    for (int i = 0; i < 200; ++i) w.Step(s, s.settings.fixedTimestep);
    float yaw = std::fabs(door->transform.WorldRotation().ToEulerDegrees().y);
    CHECK(yaw < 45.0f);                     // limit holds (30 deg + overshoot slack)
}

TEST(physics_fixed_joint_carries_body) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* a = MakeBall(s, Vec3(0, 5, 0), true);
    a->name = "A";
    auto* b = MakeBall(s, Vec3(1.5f, 5, 0));
    auto* j = b->Add<Joint>();
    j->jointType = JointType::Fixed;
    j->connected = "A";
    j->anchor = Vec3(-0.75f, 0, 0);
    PhysicsWorld w;
    for (int i = 0; i < 300; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(b->transform.position.y, 5.0, 0.15);
    CHECK_NEAR(b->transform.position.x, 1.5, 0.15);
}

TEST(physics_ccd_no_tunnel_thin_wall) {
    Scene s;
    s.settings.gravity = Vec3(0, 0, 0);
    auto* wall = s.CreatePrimitive("cube", "Wall");
    wall->transform.position = Vec3(10, 0, 0);
    wall->transform.scale = Vec3(0.1f, 10, 10);
    auto* wrb = wall->Add<Rigidbody>();
    wrb->isStatic = true;
    auto* bullet = MakeBall(s, Vec3(0, 0, 0));
    bullet->transform.scale = Vec3(0.2f, 0.2f, 0.2f);
    bullet->Get<Rigidbody>()->velocity = Vec3(100, 0, 0);
    PhysicsWorld w;
    for (int i = 0; i < 120; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK(bullet->transform.position.x < 10.0f);
}

// ---- Mesh colliders ----------------------------------------------------------
#include "Physics/MeshCollision.h"
#include <filesystem>
#include <fstream>

static std::string WriteObj(const char* name, const char* body) {
    auto p = std::filesystem::temp_directory_path() / name;
    std::ofstream(p) << body;
    return p.string();
}

static const char* kFloorObj =
    "v -10 0 -10\nv 10 0 -10\nv 10 0 10\nv -10 0 10\nf 1 3 2\nf 1 4 3\n";
static const char* kCubeObj =
    "v -0.5 -0.5 -0.5\nv 0.5 -0.5 -0.5\nv 0.5 0.5 -0.5\nv -0.5 0.5 -0.5\n"
    "v -0.5 -0.5 0.5\nv 0.5 -0.5 0.5\nv 0.5 0.5 0.5\nv -0.5 0.5 0.5\n"
    "f 1 3 2\nf 1 4 3\nf 5 6 7\nf 5 7 8\nf 1 2 6\nf 1 6 5\nf 4 7 3\nf 4 8 7\nf 1 5 8\nf 1 8 4\nf 2 3 7\nf 2 7 6\n";

// A primitive whose collider is replaced by a MeshCollider (BoxCollider would take priority).
static GameObject* MeshBody(Scene& s, const char* name, const std::string& path) {
    auto* o = s.CreatePrimitive("cube", name);
    o->Remove(o->Get<BoxCollider>());
    o->Add<MeshCollider>()->meshPath = path;
    return o;
}

static GameObject* MakeMeshFloor(Scene& s, const std::string& path) {
    auto* f = MeshBody(s, "MeshFloor", path);
    f->Add<Rigidbody>()->isStatic = true;
    return f;
}

TEST(meshcollider_bvh_query_and_raycast) {
    std::vector<Vec3> v = {{-10,0,-10},{10,0,-10},{10,0,10},{-10,0,10}};
    std::vector<uint32_t> i = {0,2,1, 0,3,2};
    phys::TriMesh t;
    t.Build(v, i);
    CHECK(t.TriangleCount() == 2);
    std::vector<int> hits;
    t.Query(AABB(Vec3(-1,-1,-1), Vec3(1,1,1)), hits);
    CHECK(!hits.empty());
    hits.clear();
    t.Query(AABB(Vec3(-1,5,-1), Vec3(1,6,1)), hits);
    CHECK(hits.empty());
    float h = 0;
    CHECK(t.Raycast(Vec3(1,5,1), Vec3(0,-1,0), 100, h));
    CHECK_NEAR(h, 5.0, 1e-3);
    CHECK(!t.Raycast(Vec3(50,5,1), Vec3(0,-1,0), 100, h));
}

TEST(meshcollider_build_hull_of_cube) {
    std::vector<Vec3> pts;
    for (int k = 0; k < 8; ++k)
        pts.push_back(Vec3((k & 1) ? 1.f : -1.f, (k & 2) ? 1.f : -1.f, (k & 4) ? 1.f : -1.f));
    phys::Hull h = phys::BuildHull(pts);
    CHECK(h.Valid());
    CHECK(h.verts.size() == 8);
    CHECK(h.planes.size() == 6);
}

TEST(meshcollider_sphere_rests_on_triangle_floor) {
    Scene s;
    s.settings.floorEnabled = false;
    MakeMeshFloor(s, WriteObj("strata_floor.obj", kFloorObj));
    auto* ball = MakeBall(s, Vec3(0.3f, 3, 0.2f));
    PhysicsWorld w;
    for (int i = 0; i < 480; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(ball->transform.position.y, 0.5, 0.05);
    CHECK(std::fabs(ball->Get<Rigidbody>()->velocity.y) < 0.3);
}

TEST(meshcollider_box_rests_on_triangle_floor) {
    Scene s;
    s.settings.floorEnabled = false;
    MakeMeshFloor(s, WriteObj("strata_floor.obj", kFloorObj));
    auto* box = s.CreatePrimitive("cube", "Box");
    box->transform.position = Vec3(0, 2, 0);
    box->Add<Rigidbody>();
    PhysicsWorld w;
    for (int i = 0; i < 480; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(box->transform.position.y, 0.5, 0.06);
}

TEST(meshcollider_dynamic_hull_rests_on_floor) {
    Scene s;
    s.settings.floorEnabled = true;
    auto* prop = MeshBody(s, "Prop", WriteObj("strata_cube.obj", kCubeObj));
    prop->transform.position = Vec3(0, 3, 0);
    prop->Add<Rigidbody>();
    PhysicsWorld w;
    for (int i = 0; i < 600; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(prop->transform.position.y, 0.5, 0.08);
}

TEST(meshcollider_hull_lands_on_box) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* ground = s.CreatePrimitive("cube", "Ground");
    ground->transform.scale = Vec3(10, 1, 10);
    ground->Add<Rigidbody>()->isStatic = true;
    auto* prop = MeshBody(s, "Prop", WriteObj("strata_cube.obj", kCubeObj));
    prop->transform.position = Vec3(0, 3, 0);
    prop->Add<Rigidbody>();
    PhysicsWorld w;
    for (int i = 0; i < 600; ++i) w.Step(s, s.settings.fixedTimestep);
    CHECK_NEAR(prop->transform.position.y, 1.0, 0.08);
}

static GameObject* MakeWall(Scene& s, Vec3 pos, int layer = 0) {
    auto* o = s.CreatePrimitive("cube", "Wall");
    o->transform.position = pos;
    o->layer = layer;
    o->Add<Rigidbody>()->isStatic = true;
    return o;
}

TEST(physics_masked_raycast_hits_and_respects_layers) {
    Scene s;
    auto* w = MakeWall(s, Vec3(0, 0, -5), 3);
    ShapeHit h;
    CHECK(PhysicsQuery::RaycastMasked(s, Ray(Vec3(0, 0, 0), Vec3(0, 0, -1)), 50, kAllLayers, h));
    CHECK(h.object == w);
    CHECK_NEAR(h.distance, 4.5, 0.01);
    CHECK_NEAR(h.normal.z, 1.0, 0.01);
    CHECK(!PhysicsQuery::RaycastMasked(s, Ray(Vec3(0, 0, 0), Vec3(0, 0, -1)), 50, 1u << 0, h));
}

TEST(physics_spherecast_hits_earlier_than_ray) {
    Scene s;
    MakeWall(s, Vec3(1.2f, 0, -5));   // misses a thin ray, catches a fat sphere
    ShapeHit h;
    CHECK(!PhysicsQuery::RaycastMasked(s, Ray(Vec3(0, 0, 0), Vec3(0, 0, -1)), 50, kAllLayers, h));
    CHECK(PhysicsQuery::SphereCast(s, Vec3(0, 0, 0), Vec3(0, 0, -1), 1.0f, 50, kAllLayers, h));
    CHECK(h.distance > 3.0f && h.distance < 5.0f);
}

TEST(physics_boxcast_and_overlap) {
    Scene s;
    auto* w = MakeWall(s, Vec3(0, 0, -5));
    ShapeHit h;
    CHECK(PhysicsQuery::BoxCast(s, Vec3(0, 0, 0), Vec3(0.5f, 0.5f, 0.5f), Vec3(0, 0, -1), 50, kAllLayers, h));
    CHECK_NEAR(h.distance, 4.0, 0.02);
    auto in = PhysicsQuery::OverlapSphere(s, Vec3(0, 0, -4), 0.6f);
    CHECK(in.size() == 1 && in[0] == w);
    CHECK(PhysicsQuery::OverlapSphere(s, Vec3(0, 20, 0), 1.0f).empty());
}

TEST(physics_materials_and_interpolation) {
    Rigidbody rb;
    CHECK(ApplyPhysicsMaterial(rb, "Ice"));
    CHECK(rb.friction < 0.1f);
    CHECK(!ApplyPhysicsMaterial(rb, "Nope"));
    PhysicsInterpolator in;
    in.Capture(1, Vec3(0, 0, 0), Quat());
    in.Capture(1, Vec3(10, 0, 0), Quat());
    PoseSample p;
    CHECK(in.Sample(1, 0.5f, p));
    CHECK_NEAR(p.position.x, 5.0, 1e-4);
    CHECK(!in.Sample(2, 0.5f, p));
}

TEST(physics_debug_lines_cover_colliders) {
    Scene s;
    MakeWall(s, Vec3(0, 0, 0));
    std::vector<DebugLine> lines;
    CollectPhysicsDebugLines(s, PhysicsDebugOptions{}, lines);
    CHECK(lines.size() >= 12);
}
