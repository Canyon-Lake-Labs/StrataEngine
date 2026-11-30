// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Core/Math.h"

using namespace strata;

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
