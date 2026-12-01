// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Core/Math.h"

using namespace strata;

TEST(math_scale_drag_ratio) {
    CHECK_NEAR(ScaleDragRatio(2.0f, 1.0f, 0.0f), 1.5f, 1e-6);
    CHECK_NEAR(ScaleDragRatio(2.0f, -10.0f, 0.0f), 0.005f, 1e-6);   // clamped to 0.01 extent
    CHECK_NEAR(ScaleDragRatio(2.0f, 0.3f, 0.5f), 2.5f / 2.0f, 1e-6); // snapped to grid
    CHECK_NEAR(ScaleDragRatio(2.0f, -1.9f, 0.5f), 0.5f / 2.0f, 1e-6); // never below one step
}

TEST(math_uniform_scale_from) {
    Vec3 s = UniformScaleFrom(Vec3(1, 2, 4), 1.5f);
    CHECK_NEAR(s.x, 1.5f, 1e-6); CHECK_NEAR(s.y, 3.0f, 1e-6); CHECK_NEAR(s.z, 6.0f, 1e-6);
    // Proportions survive the minimum clamp.
    Vec3 t = UniformScaleFrom(Vec3(1, 2, 4), 0.0f, 0.01f);
    CHECK_NEAR(t.x, 0.01f, 1e-6); CHECK_NEAR(t.y, 0.02f, 1e-6); CHECK_NEAR(t.z, 0.04f, 1e-6);
    // Re-deriving from the start state is exact (Alt toggling mid-drag relies on this).
    Vec3 u = UniformScaleFrom(Vec3(1, 2, 4), 1.0f);
    CHECK_NEAR(u.y, 2.0f, 1e-6);
}

TEST(math_vec_basics) {
    Vec3 a(1, 2, 3), b(4, 5, 6);
    CHECK_NEAR(Dot(a, b), 32, 1e-6);
    Vec3 c = Cross(Vec3(1, 0, 0), Vec3(0, 1, 0));
    CHECK_NEAR(c.z, 1, 1e-6);
    CHECK_NEAR(Length(Normalize(Vec3(3, 0, 4))), 1, 1e-6);
}

TEST(math_quat_euler_roundtrip) {
    Vec3 e(25, -40, 10);
    Vec3 back = Quat::FromEuler(e).ToEulerDegrees();
    CHECK_NEAR(back.x, e.x, 1e-3);
    CHECK_NEAR(back.y, e.y, 1e-3);
    CHECK_NEAR(back.z, e.z, 1e-3);
}

TEST(math_quat_forward_is_minus_z) {
    Vec3 f = Quat().Forward();
    CHECK_NEAR(f.z, -1, 1e-6);
    Vec3 r = Quat::FromEuler(Vec3(0, 90, 0)).Forward();   // yaw left -> -X
    CHECK_NEAR(std::fabs(r.x), 1, 1e-5);
}

TEST(math_mat4_inverse) {
    Mat4 m = Mat4::TRS(Vec3(1, 2, 3), Quat::FromEuler(Vec3(10, 20, 30)), Vec3(2, 2, 2));
    Vec3 p(0.5f, -1, 2);
    Vec3 q = m.Inverse().TransformPoint(m.TransformPoint(p));
    CHECK_NEAR(q.x, p.x, 1e-4); CHECK_NEAR(q.y, p.y, 1e-4); CHECK_NEAR(q.z, p.z, 1e-4);
}

TEST(math_ray_aabb) {
    AABB box(Vec3(-1, -1, -1), Vec3(1, 1, 1));
    float tn, tf;
    CHECK(RayAABB(Ray{Vec3(0, 0, 5), Vec3(0, 0, -1)}, box, tn, tf));
    CHECK_NEAR(tn, 4, 1e-5);
    CHECK(!RayAABB(Ray{Vec3(0, 5, 5), Vec3(0, 0, -1)}, box, tn, tf));
}

TEST(math_aabb_transformed) {
    AABB box(Vec3(-1, -1, -1), Vec3(1, 1, 1));
    AABB t = box.Transformed(Mat4::TRS(Vec3(10, 0, 0), Quat(), Vec3(1, 1, 1)));
    CHECK_NEAR(t.Center().x, 10, 1e-5);
}

TEST(view_move_forward_matches_camera_forward) {
    for (float yaw : {0.0f, 30.0f, 90.0f, -90.0f, 135.0f, 180.0f}) {
        Vec3 fwd = Quat::FromEuler({0, yaw, 0}).Forward();
        Vec3 right = Quat::FromEuler({0, yaw, 0}).Right();
        float x, z;
        ViewMoveXZ(yaw, 1, 0, x, z);          // W
        CHECK_NEAR(x, fwd.x, 1e-4); CHECK_NEAR(z, fwd.z, 1e-4);
        ViewMoveXZ(yaw, -1, 0, x, z);         // S
        CHECK_NEAR(x, -fwd.x, 1e-4); CHECK_NEAR(z, -fwd.z, 1e-4);
        ViewMoveXZ(yaw, 0, 1, x, z);          // D
        CHECK_NEAR(x, right.x, 1e-4); CHECK_NEAR(z, right.z, 1e-4);
        ViewMoveXZ(yaw, 0, -1, x, z);         // A
        CHECK_NEAR(x, -right.x, 1e-4); CHECK_NEAR(z, -right.z, 1e-4);
    }
}
