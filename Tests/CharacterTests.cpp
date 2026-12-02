// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Physics/CharacterMotor.h"
#include "Scene/Scene.h"
#include <algorithm>
#include <functional>

using namespace strata;

namespace {

// A scene with one script-driven character whose feet start at `feet`.
// Yaw 0 faces -Z; yaw -90 faces +X.
struct Rig {
    Scene s;
    GameObject* player = nullptr;
    CharacterController* cc = nullptr;

    explicit Rig(Vec3 feet = Vec3(), bool floor = true, float yaw = 0.0f) {
        s.settings.floorEnabled = floor;
        s.settings.floorY = 0.0f;
        player = s.CreateObject("Player");
        player->transform.position = feet;
        player->transform.euler = Vec3(0, yaw, 0);
        cc = player->Add<CharacterController>();
        cc->readInput = false;
    }

    GameObject* Box(Vec3 center, Vec3 size, Vec3 euler = Vec3()) {
        auto* o = s.CreatePrimitive("cube");
        o->transform.position = center;
        o->transform.scale = size;
        o->transform.euler = euler;
        return o;
    }

    // Runs `seconds` of simulation at `fps`; perFrame runs before each update.
    void Run(float seconds, float fps = 60.0f, const std::function<void()>& perFrame = {}) {
        int frames = (int)std::lround(seconds * fps);
        for (int i = 0; i < frames; ++i) {
            if (perFrame) perFrame();
            CharacterMotor::Update(s, *cc, 1.0f / fps);
        }
    }

    Vec3 Pos() const { return player->transform.position; }
    float SpeedXZ() const { return std::sqrt(cc->velocity.x * cc->velocity.x + cc->velocity.z * cc->velocity.z); }
};

} // namespace

// 1. Standing: no drift, no sinking, grounded.
TEST(char_standing_still) {
    Rig r;
    r.Run(2.0f);
    CHECK_NEAR(r.Pos().x, 0, 1e-4);
    CHECK_NEAR(r.Pos().y, 0, 1e-3);
    CHECK_NEAR(r.Pos().z, 0, 1e-4);
    CHECK(r.cc->grounded);
    CHECK(Length(r.cc->velocity) < 1e-3f);
}

// 2. Walking forward reaches walkSpeed along the facing direction.
TEST(char_walk_forward) {
    Rig r;
    r.cc->moveInput = Vec2(0, 1);
    r.Run(2.0f);
    CHECK_NEAR(r.SpeedXZ(), r.cc->walkSpeed, 0.01);
    CHECK(r.Pos().z < -8.0f);   // ~4.5 m/s for 2 s minus a short ramp-up
    CHECK_NEAR(r.Pos().x, 0, 1e-3);
    CHECK_NEAR(r.Pos().y, 0, 1e-3);
    CHECK(r.cc->grounded);
}

// 3. Sprinting reaches sprintSpeed.
TEST(char_sprint) {
    Rig r;
    r.cc->moveInput = Vec2(0, 1);
    r.cc->sprintInput = true;
    r.Run(2.0f);
    CHECK_NEAR(r.SpeedXZ(), r.cc->sprintSpeed, 0.01);
}

// 4. Backward moves +Z at walk speed.
TEST(char_walk_backward) {
    Rig r;
    r.cc->moveInput = Vec2(0, -1);
    r.Run(1.0f);
    CHECK(r.cc->velocity.z > r.cc->walkSpeed - 0.01f);
    CHECK(r.Pos().z > 3.5f);
}

// 5. Strafing moves along the right vector (+X at yaw 0).
TEST(char_strafe) {
    Rig r;
    r.cc->moveInput = Vec2(1, 0);
    r.Run(1.0f);
    CHECK_NEAR(r.cc->velocity.x, r.cc->walkSpeed, 0.01);
    CHECK_NEAR(r.Pos().z, 0, 1e-3);
}

// 6. Diagonal input is normalized: no faster than straight movement.
TEST(char_diagonal_normalized) {
    Rig r;
    r.cc->moveInput = Vec2(1, 1);
    r.Run(1.0f);
    CHECK_NEAR(r.SpeedXZ(), r.cc->walkSpeed, 0.01);
    CHECK_NEAR(r.cc->velocity.x, -r.cc->velocity.z, 0.01);
}

// 7. Stopping: deceleration brings the character to rest quickly.
TEST(char_stop_decelerates) {
    Rig r;
    r.cc->moveInput = Vec2(0, 1);
    r.Run(1.0f);
    r.cc->moveInput = Vec2();
    r.Run(0.25f);
    CHECK(r.SpeedXZ() < 1e-3f);
}

// 8. Jump apex matches jumpHeight.
TEST(char_jump_height) {
    Rig r;
    r.Run(0.1f);
    r.cc->RequestJump();
    r.cc->jumpHeld = true;
    float top = 0;
    r.Run(1.5f, 60.0f, [&] { top = std::max(top, r.Pos().y); });
    CHECK_NEAR(top, r.cc->jumpHeight, 0.02);
    CHECK(r.cc->grounded);
    CHECK_NEAR(r.Pos().y, 0, 1e-3);
}

// 9. Falling is capped at maxFallSpeed and lands without sinking or bouncing.
TEST(char_fall_and_land) {
    Rig r(Vec3(0, 60, 0));
    float minVy = 0, minY = 1e9f;
    r.Run(5.0f, 60.0f, [&] { minVy = std::min(minVy, r.cc->velocity.y); minY = std::min(minY, r.Pos().y); });
    CHECK(minVy >= -r.cc->maxFallSpeed - 1e-3f);
    CHECK(minVy < -r.cc->maxFallSpeed + 0.5f);
    CHECK(minY > -0.02f);
    CHECK(r.cc->grounded);
    CHECK_NEAR(r.Pos().y, 0, 1e-3);
    CHECK_NEAR(r.cc->velocity.y, 0, 1e-4);
}

namespace {

// A ramp rising along +X at `deg` degrees whose surface meets y=0 at x=x0.
GameObject* Ramp(Rig& r, float deg, float x0 = 1.0f, float len = 20.0f) {
    float a = Radians(deg), t = 0.2f;
    Vec3 along(std::cos(a), std::sin(a), 0), up(-std::sin(a), std::cos(a), 0);
    Vec3 c = Vec3(x0, 0, 0) + along * (len * 0.5f) - up * (t * 0.5f);
    return r.Box(c, Vec3(len, t, 6), Vec3(0, 0, deg));
}

float RampY(float deg, float x, float x0 = 1.0f) { return (x - x0) * std::tan(Radians(deg)); }

} // namespace

// 10. Walking up a walkable slope: climbs at walk speed, stays grounded, reports the angle.
TEST(char_slope_up) {
    Rig r(Vec3(), true, -90.0f);
    Ramp(r, 30.0f);
    r.cc->moveInput = Vec2(0, 1);
    r.Run(2.0f);
    float surf = RampY(30.0f, r.Pos().x);
    CHECK(r.Pos().x > 6.0f);
    CHECK(r.Pos().y > surf - 0.02f);
    CHECK(r.Pos().y < surf + 0.1f);
    CHECK(r.cc->grounded);
    CHECK_NEAR(r.cc->slopeAngle, 30.0, 0.5);
    CHECK_NEAR(Length(r.cc->velocity), r.cc->walkSpeed, 0.05);
}

// 11. A slope steeper than maxSlope acts as a wall.
TEST(char_slope_too_steep) {
    Rig r(Vec3(), true, -90.0f);
    Ramp(r, 60.0f);
    r.cc->moveInput = Vec2(0, 1);
    float top = 0;
    r.Run(3.0f, 60.0f, [&] { top = std::max(top, r.Pos().y); });
    CHECK(top < 0.45f);
    CHECK(r.Pos().x < 1.5f);
}

// 12. Walking down a slope stays glued to it (no hopping).
TEST(char_slope_down) {
    float startX = 10.0f;
    Rig r(Vec3(startX, RampY(30.0f, startX) + 0.06f, 0), true, 90.0f);
    Ramp(r, 30.0f);
    r.Run(0.2f);
    CHECK(r.cc->grounded);
    r.cc->moveInput = Vec2(0, 1);
    int airFrames = 0;
    r.Run(1.5f, 60.0f, [&] { if (!r.cc->grounded) ++airFrames; });
    CHECK(airFrames == 0);
    CHECK(r.Pos().x < 5.0f);
    CHECK_NEAR(r.Pos().y, RampY(30.0f, r.Pos().x), 0.1);
}

// 13. Walls stop the character at its radius without penetration.
TEST(char_wall_blocks) {
    Rig r;
    r.Box(Vec3(0, 1.5f, -3), Vec3(10, 3, 0.2f));
    r.cc->moveInput = Vec2(0, 1);
    r.Run(2.0f);
    CHECK(r.Pos().z > -2.9f + r.cc->radius - 0.01f);
    CHECK(r.Pos().z < -2.4f);
    CHECK(r.cc->hitWall);
    CHECK(std::fabs(r.cc->velocity.z) < 0.05f);
    CHECK_NEAR(r.Pos().y, 0, 1e-3);
}

// 14. Moving into a wall at an angle slides along it.
TEST(char_wall_slide) {
    Rig r;
    r.Box(Vec3(0, 1.5f, -3), Vec3(40, 3, 0.2f));
    r.cc->moveInput = Vec2(1, 1);
    r.Run(2.0f);
    CHECK(r.Pos().z > -2.9f + r.cc->radius - 0.01f);
    CHECK(r.Pos().x > 3.0f);
}

// 15. Jumping while pressed against a wall: full height, no sticking, lands normally.
TEST(char_jump_near_wall) {
    Rig r;
    r.Box(Vec3(0, 2.5f, -1), Vec3(10, 5, 0.2f));
    r.cc->moveInput = Vec2(0, 1);
    r.Run(0.5f);
    r.cc->RequestJump();
    r.cc->jumpHeld = true;
    float top = 0;
    int airFrames = 0;
    r.Run(1.5f, 60.0f, [&] { top = std::max(top, r.Pos().y); if (!r.cc->grounded) ++airFrames; });
    CHECK_NEAR(top, r.cc->jumpHeight, 0.03);
    CHECK(r.cc->grounded);
    CHECK_NEAR(r.Pos().y, 0, 1e-3);
    // Airtime of a 1.2 m jump at g=22 is ~0.66 s (40 frames); sticking would lengthen it.
    CHECK(airFrames < 44);
    CHECK(r.Pos().z > -0.9f + r.cc->radius - 0.01f);
}

// 16. Uneven ground (bumps below stepHeight) does not stop the character.
TEST(char_uneven_ground) {
    Rig r;
    float heights[] = {0.1f, 0.25f, 0.05f, 0.3f, 0.15f, 0.2f};
    for (int i = 0; i < 6; ++i) r.Box(Vec3(0, heights[i] * 0.5f, -1.5f - 1.2f * i), Vec3(4, heights[i], 0.5f));
    r.cc->moveInput = Vec2(0, 1);
    float top = 0;
    r.Run(3.0f, 60.0f, [&] { top = std::max(top, r.Pos().y); });
    CHECK(r.Pos().z < -10.0f);
    CHECK(top < 0.45f);
    CHECK(r.cc->grounded);
}

// 17. Doorways: a 0.9 m gap passes a 0.7 m capsule, even off-center; a 0.6 m gap does not.
TEST(char_doorways) {
    auto run = [](float gap, float startX) {
        Rig r(Vec3(startX, 0, 0));
        float half = gap * 0.5f;
        r.Box(Vec3(-half - 2.5f, 1.5f, -3), Vec3(5, 3, 0.3f));
        r.Box(Vec3(half + 2.5f, 1.5f, -3), Vec3(5, 3, 0.3f));
        r.cc->moveInput = Vec2(0, 1);
        r.Run(3.0f);
        return r.Pos();
    };
    CHECK(run(0.9f, 0.0f).z < -6.0f);
    Vec3 off = run(0.9f, 0.2f);
    CHECK(off.z < -5.0f);
    CHECK(std::fabs(off.x) < 0.45f);
    // Blocked where the round capsule touches both door edges, short of the wall face.
    float rr = 0.35f + 0.015f;
    float nest = std::sqrt(rr * rr - 0.3f * 0.3f);
    Vec3 blocked = run(0.6f, 0.0f);
    CHECK(blocked.z > -2.85f + nest - 0.01f);
    CHECK(std::fabs(blocked.x) < 0.01f);
}

// 18. Stairs: climbs 0.25 m risers and walks back down staying grounded.
TEST(char_stairs) {
    Rig r;
    const int n = 8;
    const float rise = 0.25f, depth = 0.4f;
    for (int i = 0; i < n; ++i) {
        float top = rise * (i + 1);
        r.Box(Vec3(0, top * 0.5f, -2 - depth * i - depth * 0.5f), Vec3(3, top, depth));
    }
    float landing = rise * n;
    r.Box(Vec3(0, landing * 0.5f, -2 - depth * n - 10), Vec3(3, landing, 20));
    r.cc->moveInput = Vec2(0, 1);
    r.Run(2.5f);
    CHECK_NEAR(r.Pos().y, landing, 0.01);
    CHECK(r.Pos().z < -6.0f);
    r.cc->moveInput = Vec2(0, -1);
    int airFrames = 0;
    r.Run(3.5f, 60.0f, [&] { if (!r.cc->grounded) ++airFrames; });
    CHECK_NEAR(r.Pos().y, 0, 0.01);
    CHECK(r.Pos().z > 0.0f);
    CHECK(airFrames <= 2);
}

// 19. A ledge taller than stepHeight blocks.
TEST(char_step_too_high) {
    Rig r;
    r.Box(Vec3(0, 0.3f, -4), Vec3(4, 0.6f, 4));
    r.cc->moveInput = Vec2(0, 1);
    r.Run(2.0f);
    CHECK_NEAR(r.Pos().y, 0, 1e-3);
    CHECK(r.Pos().z > -2.0f + r.cc->radius - 0.01f);
}

// 20. Frame-rate independence: distance walked and jump apex match from 20 to 240 fps.
TEST(char_frame_rate_independent) {
    auto run = [](float fps, float& apex) {
        Rig r;
        r.cc->moveInput = Vec2(0, 1);
        r.Run(1.0f, fps);
        float dist = -r.Pos().z;
        r.cc->moveInput = Vec2();
        r.cc->RequestJump();
        r.cc->jumpHeld = true;
        apex = 0;
        r.Run(1.0f, fps, [&] { apex = std::max(apex, r.Pos().y); });
        return dist;
    };
    float apexRef = 0, apex = 0;
    float ref = run(60.0f, apexRef);
    for (float fps : {20.0f, 30.0f, 144.0f, 240.0f}) {
        CHECK_NEAR(run(fps, apex), ref, 0.03);
        CHECK_NEAR(apex, apexRef, 0.02);
    }
    // Frames longer than kMaxFrameDt are clamped instead of exploding.
    Rig r;
    r.Run(1.0f, 4.0f);
    CHECK_NEAR(r.Pos().y, 0, 1e-3);
}

// 20b. The geometry cases hold at low and high frame rates, not only at 60 fps.
TEST(char_geometry_low_high_fps) {
    for (float fps : {20.0f, 30.0f, 144.0f, 240.0f}) {
        {   // stairs up then down
            Rig r;
            for (int i = 0; i < 8; ++i) {
                float top = 0.25f * (i + 1);
                r.Box(Vec3(0, top * 0.5f, -2 - 0.4f * i - 0.2f), Vec3(3, top, 0.4f));
            }
            r.Box(Vec3(0, 1.0f, -2 - 3.2f - 10), Vec3(3, 2.0f, 20));
            r.cc->moveInput = Vec2(0, 1);
            r.Run(2.5f, fps);
            CHECK_NEAR(r.Pos().y, 2.0, 0.01);
            r.cc->moveInput = Vec2(0, -1);
            r.Run(3.5f, fps);
            CHECK_NEAR(r.Pos().y, 0, 0.01);
            CHECK(r.Pos().z > 0.0f);
        }
        {   // walkable slope up, steep slope blocked
            Rig up(Vec3(), true, -90.0f);
            Ramp(up, 30.0f);
            up.cc->moveInput = Vec2(0, 1);
            up.Run(2.0f, fps);
            CHECK(up.cc->grounded);
            CHECK(up.Pos().x > 6.0f);
            Rig steep(Vec3(), true, -90.0f);
            Ramp(steep, 60.0f);
            steep.cc->moveInput = Vec2(0, 1);
            steep.Run(3.0f, fps);
            CHECK(steep.Pos().y < 0.45f);
        }
        {   // slope down stays glued
            Rig r(Vec3(10.0f, RampY(30.0f, 10.0f) + 0.06f, 0), true, 90.0f);
            Ramp(r, 30.0f);
            r.Run(0.2f, fps);
            r.cc->moveInput = Vec2(0, 1);
            int air = 0;
            r.Run(1.5f, fps, [&] { if (!r.cc->grounded) ++air; });
            CHECK(air == 0);
        }
        {   // inside corner: settles, no penetration
            Rig r;
            r.Box(Vec3(0, 1.5f, -3), Vec3(20, 3, 0.2f));
            r.Box(Vec3(3, 1.5f, 0), Vec3(0.2f, 3, 20));
            r.cc->moveInput = Vec2(1, 1);
            r.Run(2.5f, fps);
            CHECK(r.Pos().x < 2.9f - r.cc->radius + 0.01f);
            CHECK(r.Pos().z > -2.9f + r.cc->radius - 0.01f);
        }
        {   // jump against a wall reaches full height
            Rig r;
            r.Box(Vec3(0, 2.5f, -1), Vec3(10, 5, 0.2f));
            r.cc->moveInput = Vec2(0, 1);
            r.Run(0.5f, fps);
            r.cc->RequestJump();
            r.cc->jumpHeld = true;
            float top = 0;
            r.Run(1.5f, fps, [&] { top = std::max(top, r.Pos().y); });
            CHECK_NEAR(top, r.cc->jumpHeight, 0.04);
            CHECK(r.cc->grounded);
        }
        {   // doorway passes
            Rig r(Vec3(0.2f, 0, 0));
            r.Box(Vec3(-0.45f - 2.5f, 1.5f, -3), Vec3(5, 3, 0.3f));
            r.Box(Vec3(0.45f + 2.5f, 1.5f, -3), Vec3(5, 3, 0.3f));
            r.cc->moveInput = Vec2(0, 1);
            r.Run(3.0f, fps);
            CHECK(r.Pos().z < -5.0f);
        }
    }
}

// 21. Repeated jumps: every hop reaches the same height and the character never sinks.
TEST(char_repeated_jumps) {
    Rig r;
    r.cc->jumpHeld = true;
    std::vector<float> apexes;
    float apex = 0, minY = 0;
    bool air = false;
    r.Run(6.0f, 60.0f, [&] {
        minY = std::min(minY, r.Pos().y);
        if (r.cc->grounded) {
            if (air) { if (apex > 0.05f) apexes.push_back(apex); air = false; }
            r.cc->RequestJump();
        } else {
            air = true;
            apex = std::max(apex, r.Pos().y);
        }
        if (r.cc->grounded) apex = 0;
    });
    CHECK(apexes.size() >= 7);
    for (float a : apexes) CHECK_NEAR(a, r.cc->jumpHeight, 0.03);
    CHECK(minY > -1e-3f);
}

// 22. Turning and looking around while moving: speed holds, motion follows the view yaw,
// and pitch does not slow ground movement.
TEST(char_move_while_looking) {
    Rig r;
    r.cc->moveInput = Vec2(0, 1);
    r.Run(0.5f);
    float speedMin = 1e9f;
    r.Run(2.0f, 60.0f, [&] {
        r.cc->targetYaw += 1.5f;      // 90 deg/s
        r.cc->targetPitch = 80.0f;    // looking at the floor
        speedMin = std::min(speedMin, r.SpeedXZ());
    });
    CHECK(speedMin > r.cc->walkSpeed - 0.05f);
    float fx, fz;
    ViewMoveXZ(r.cc->yaw, 1.0f, 0.0f, fx, fz);
    float sp = r.SpeedXZ();
    CHECK((r.cc->velocity.x * fx + r.cc->velocity.z * fz) / sp > 0.98f);
    CHECK_NEAR(r.cc->pitch, 80.0, 1e-3);
    // The body turns with the view in first person.
    Vec3 f = r.player->transform.Forward();
    CHECK(f.x * fx + f.z * fz > 0.999f);
}

// 23. Corners: pushing into an inside corner settles without jitter or penetration;
// brushing an outside corner slides around it.
TEST(char_corners) {
    {
        Rig r;
        r.Box(Vec3(0, 1.5f, -3), Vec3(20, 3, 0.2f));
        r.Box(Vec3(3, 1.5f, 0), Vec3(0.2f, 3, 20));
        r.cc->moveInput = Vec2(1, 1);
        r.Run(2.5f);
        Vec3 settled = r.Pos();
        r.Run(0.5f);
        CHECK(Length(r.Pos() - settled) < 1e-3f);
        CHECK(r.Pos().x < 2.9f - r.cc->radius + 0.01f);
        CHECK(r.Pos().z > -2.9f + r.cc->radius - 0.01f);
    }
    {
        Rig r(Vec3(1.2f, 0, 0));
        r.Box(Vec3(0, 1.5f, -3), Vec3(2, 3, 2));
        r.cc->moveInput = Vec2(0, 1);
        r.Run(3.0f);
        CHECK(r.Pos().z < -5.0f);
        CHECK(r.Pos().x > 1.0f + r.cc->radius - 0.01f);
    }
}

// 24. No tunneling through thin walls or floors at extreme speed and low frame rate.
TEST(char_no_tunneling) {
    {
        Rig r;
        r.cc->walkSpeed = 200.0f;
        r.cc->acceleration = 1e5f;
        r.Box(Vec3(0, 1.5f, -5), Vec3(10, 3, 0.05f));
        r.cc->moveInput = Vec2(0, 1);
        r.Run(1.0f, 20.0f);
        CHECK(r.Pos().z > -5.0f);
    }
    {
        Rig r(Vec3(0, 300, 0), false);
        r.cc->maxFallSpeed = 300.0f;
        r.cc->gravity = 200.0f;
        r.Box(Vec3(0, -0.025f, 0), Vec3(4, 0.05f, 4));
        r.Run(3.0f, 20.0f);
        CHECK_NEAR(r.Pos().y, 0, 0.01);
        CHECK(r.cc->grounded);
    }
}

// 25. Ceilings stop upward motion immediately and the character falls back.
TEST(char_ceiling) {
    Rig r;
    r.Box(Vec3(0, 2.7f, 0), Vec3(6, 1, 6));   // underside at y=2.2: 0.4 m headroom
    r.cc->RequestJump();
    r.cc->jumpHeld = true;
    float top = 0;
    bool hit = false;
    r.Run(1.0f, 60.0f, [&] { top = std::max(top, r.Pos().y); hit = hit || r.cc->hitCeiling; });
    CHECK(hit);
    CHECK(top < 0.4f + 0.01f);
    CHECK(r.cc->grounded);
    CHECK_NEAR(r.Pos().y, 0, 1e-3);
}

// 26. Coyote time: a jump pressed just after walking off a ledge still fires; a late one does not.
TEST(char_coyote_time) {
    auto run = [](int framesAfterEdge) {
        Rig r(Vec3(), false);
        r.Box(Vec3(0, -0.5f, 0), Vec3(4, 1, 4));   // platform top at y=0, edge at z=-2
        r.cc->moveInput = Vec2(0, 1);
        int air = -1;
        float maxVy = -1e9f;
        r.Run(2.0f, 60.0f, [&] {
            if (air < 0 && !r.cc->grounded && r.Pos().z < -1.0f) air = 0;
            else if (air >= 0) ++air;
            if (air == framesAfterEdge) r.cc->RequestJump();
            if (air > framesAfterEdge) maxVy = std::max(maxVy, r.cc->velocity.y);
        });
        return maxVy;
    };
    CHECK(run(3) > 3.0f);     // 0.05 s after the edge: jumps
    CHECK(run(15) < 0.0f);    // 0.25 s after the edge: keeps falling
}

// 27. Jump buffer: a press shortly before landing jumps on touchdown; an early one is dropped.
TEST(char_jump_buffer) {
    auto run = [](int pressFrame, int& landFrame) {
        Rig r(Vec3(0, 1.0f, 0));
        r.cc->jumpHeld = true;
        int frame = 0;
        landFrame = -1;
        float maxVy = -1e9f;
        r.Run(1.5f, 60.0f, [&] {
            if (frame == pressFrame) r.cc->RequestJump();
            if (landFrame < 0 && r.cc->grounded && frame > 0) landFrame = frame;
            if (landFrame >= 0) maxVy = std::max(maxVy, r.cc->velocity.y);
            ++frame;
        });
        return maxVy;
    };
    int land = 0, unused = 0;
    run(-1, land);
    CHECK(land > 10);
    CHECK(run(land - 4, unused) > 3.0f);    // ~0.07 s early: buffered
    CHECK(run(land - 20, unused) < 0.5f);   // ~0.33 s early: dropped
}

// 28. Variable jump height: releasing jump early cuts the rise (player-driven input only).
TEST(char_variable_jump) {
    auto apex = [](int holdFrames) {
        Rig r;
        r.cc->readInput = true;   // Update never polls devices; jumpHeld is driven below
        r.cc->RequestJump();
        int frame = 0;
        float top = 0;
        r.Run(1.0f, 60.0f, [&] {
            r.cc->jumpHeld = frame++ < holdFrames;
            top = std::max(top, r.Pos().y);
        });
        return top;
    };
    float full = apex(1000), tap = apex(3);
    CHECK_NEAR(full, 1.2, 0.02);
    CHECK(tap < full * 0.5f);
    CHECK(tap > 0.1f);
}

// 29. Air jumps: maxAirJumps=1 allows exactly one extra jump before landing.
TEST(char_air_jumps) {
    Rig r;
    r.cc->maxAirJumps = 1;
    r.cc->jumpHeld = true;
    int frame = 0, rises = 0;
    float prevVy = 0;
    r.Run(3.0f, 60.0f, [&] {
        if (frame == 0 || frame == 20 || frame == 40) r.cc->RequestJump();
        if (r.cc->velocity.y > 3.0f && prevVy <= 3.0f) ++rises;
        prevVy = r.cc->velocity.y;
        ++frame;
    });
    CHECK(rises == 2);
    CHECK(r.cc->grounded);
    CHECK(r.cc->airJumpsUsed == 0);
}

// 30. Free fly: moves along the view direction including pitch, no gravity, still collides.
TEST(char_free_fly) {
    Rig r(Vec3(0, 5, 0), false);
    r.cc->mode = CharacterMode::FreeFly;
    r.Run(0.1f);
    r.cc->targetPitch = 45.0f;
    r.cc->moveInput = Vec2(0, 1);
    r.Run(1.0f);
    CHECK(r.Pos().y > 5.0f + 4.0f);
    CHECK(r.Pos().z < -4.0f);
    CHECK_NEAR(Length(r.cc->velocity), r.cc->flySpeed, 0.05);
    r.cc->moveInput = Vec2();
    r.Run(1.0f);
    CHECK(Length(r.cc->velocity) < 1e-3f);   // hovers, no gravity
    float y = r.Pos().y;
    r.Run(1.0f);
    CHECK_NEAR(r.Pos().y, y, 1e-3);
    // Flying straight up into a slab stops below it.
    Rig c(Vec3(0, 1, 0), false);
    c.cc->mode = CharacterMode::FreeFly;
    c.Box(Vec3(0, 6, 0), Vec3(6, 1, 6));
    c.cc->verticalInput = 1.0f;
    c.Run(2.0f);
    CHECK(c.Pos().y + c.cc->height < 5.5f + 1e-3f);
    CHECK(c.cc->hitCeiling);
}

// 31. Spectator passes through geometry; switching back to first person lands on the floor.
TEST(char_spectator_and_mode_switch) {
    Rig r(Vec3(0, 0.5f, 0));
    r.cc->mode = CharacterMode::Spectator;
    r.Box(Vec3(0, 1.5f, -3), Vec3(10, 3, 0.2f));
    r.cc->moveInput = Vec2(0, 1);
    r.Run(1.5f);
    CHECK(r.Pos().z < -5.0f);
    CHECK(!r.cc->hitWall);
    r.cc->moveInput = Vec2();
    r.cc->mode = CharacterMode::FirstPerson;
    r.Run(1.5f);
    CHECK(r.cc->grounded);
    CHECK_NEAR(r.Pos().y, 0, 1e-3);
}

// 32. Top-down: movement ignores the look yaw (W is always world -Z) and the body faces travel.
TEST(char_top_down) {
    Rig r(Vec3(), true, 90.0f);
    r.cc->mode = CharacterMode::TopDown;
    r.cc->moveInput = Vec2(1, 0);
    r.Run(1.0f);
    CHECK(r.Pos().x > 3.0f);
    CHECK(std::abs(r.Pos().z) < 1e-3f);
    Vec3 f = r.player->transform.Forward();
    CHECK(f.x > 0.95f);
}

// 33. Cameras: first person sits at eye height; third person trails behind the look
// direction and is pulled in front of a wall instead of clipping through it.
TEST(char_cameras) {
    Rig r;
    GameObject* cam = r.s.CreateObject("Cam", r.player);
    cam->Add<CameraComponent>();
    r.Run(0.1f);
    CharacterMotor::UpdateCamera(r.s, *r.cc);
    Vec3 cp = cam->transform.WorldPosition();
    CHECK_NEAR(cp.y, r.cc->eyeHeight, 1e-3);
    CHECK_NEAR(cp.x, 0, 1e-3);
    CHECK_NEAR(cp.z, 0, 1e-3);

    r.cc->mode = CharacterMode::ThirdPerson;
    r.Run(0.1f);
    CharacterMotor::UpdateCamera(r.s, *r.cc);
    cp = cam->transform.WorldPosition();
    CHECK_NEAR(cp.z, r.cc->cameraOffset.z, 1e-3);   // yaw 0 looks down -Z, so behind is +Z
    CHECK_NEAR(cp.y, r.cc->eyeHeight + r.cc->cameraOffset.y, 1e-3);

    r.Box(Vec3(0, 2, 2.5f), Vec3(6, 4, 0.2f));      // wall 2.4..2.6 behind the player
    CharacterMotor::UpdateCamera(r.s, *r.cc);
    cp = cam->transform.WorldPosition();
    CHECK(cp.z < 2.4f - 0.15f);
    CHECK(cp.z > 1.0f);
}

// 34. Falling below fallResetY teleports back to the play-start position with no velocity.
TEST(char_fall_reset) {
    Rig r(Vec3(2, 0, 3), false);
    r.cc->fallResetY = -5.0f;
    r.Run(1.0f);   // free fall from y=0 crosses -5 at ~1 s
    float lowest = 0;
    r.Run(1.5f, 60.0f, [&] { lowest = std::min(lowest, r.Pos().y); });
    CHECK(lowest > -5.0f - 1.0f);   // never falls far past the reset line
    r.cc->respawnOnFall = false;
    r.Run(2.0f);
    CHECK(r.Pos().y < -10.0f);
    r.cc->respawnOnFall = true;
    r.Run(1.0f / 60.0f);
    CHECK_NEAR(r.Pos().x, 2, 1e-3);
    CHECK_NEAR(r.Pos().z, 3, 1e-3);
    CHECK(r.Pos().y > -1.0f);
}

// The debug and fall-reset fields survive a scene save/load.
TEST(char_debug_fields_roundtrip) {
    Rig a;
    a.cc->showDebug = true;
    a.cc->respawnOnFall = false;
    a.cc->fallResetY = -12.5f;
    Scene b;
    CHECK(b.FromJson(a.s.ToJson()));
    auto* p = b.Find("Player");
    auto* cc = p ? p->Get<CharacterController>() : nullptr;
    CHECK(cc && cc->showDebug && !cc->respawnOnFall);
    CHECK(cc && std::fabs(cc->fallResetY + 12.5f) < 1e-5f);
    Rig d;
    CHECK(!d.cc->showDebug);
}

#include "Core/FileSystem.h"

// The first and third person templates drive the player with the native controller,
// not a Lua movement script.
TEST(char_templates_use_native_controller) {
    int checked = 0;
    for (const char* base : {"Templates", "../Templates", "../../Templates"}) {
        for (const char* t : {"first_person", "third_person"}) {
            fs::Path scene = fs::Path(base) / t / "Assets/Scenes/Main.strscene";
            if (!fs::Exists(scene)) continue;
            Scene s;
            std::string err;
            CHECK(s.Load(scene.string(), &err));
            int controllers = 0;
            for (auto& o : s.Objects()) {
                if (auto* cc = o->Get<CharacterController>()) {
                    ++controllers;
                    CHECK(cc->readInput);
                    CHECK(cc->mode == (std::string(t) == "first_person" ? CharacterMode::FirstPerson
                                                                         : CharacterMode::ThirdPerson));
                    if (auto* sc = o->Get<ScriptComponent>())
                        CHECK(sc->scriptPath.find("controller") == std::string::npos);
                }
            }
            CHECK(controllers == 1);
            ++checked;
        }
        if (checked) break;
    }
    CHECK(checked == 2);   // templates must be reachable from the test working directory
}

#include "Platform/Input.h"
#include "Runtime/Runtime.h"

namespace {
// Key events as the window callback delivers them (1 = GLFW_PRESS, 0 = GLFW_RELEASE).
void Press(Key k) { Input::OnKey((int)k, 0, 1, 0); }
void Release(Key k) { Input::OnKey((int)k, 0, 0, 0); }
} // namespace

// Plays each shipped template the way StrataPlayer does: scene file -> Runtime::Start ->
// Runtime::Update every frame, with keys fed through Input's window callbacks. Closes the
// start menu, stands, walks and jumps at a low, normal and high frame rate.
TEST(char_template_scenes_playable) {
    int played = 0;
    for (const char* base : {"Templates", "../Templates", "../../Templates"}) {
        for (const char* t : {"first_person", "third_person"}) {
            fs::Path path = fs::Path(base) / t / "Assets/Scenes/Main.strscene";
            if (!fs::Exists(path)) continue;
            for (int fps : {30, 60, 144}) {
                Scene s;
                CHECK(s.Load(path.string()));
                GameObject* p = s.Find("Player");
                auto* cc = p ? p->Get<CharacterController>() : nullptr;
                CHECK(cc != nullptr);
                if (!cc) continue;
                Input::Reset();
                Input::SetGameplayBlocked(false);
                Runtime rt;
                rt.Start(s);
                const float dt = 1.0f / fps;
                float lowest = 1e9f, highest = -1e9f;
                auto run = [&](float seconds) {
                    int n = std::max(1, (int)std::lround(seconds * fps));
                    for (int i = 0; i < n; ++i) {
                        rt.Update(dt);
                        Input::EndFrame();
                        float y = CharacterMotor::Feet(*cc).y;
                        lowest = std::min(lowest, y);
                        highest = std::max(highest, y);
                    }
                };
                if (rt.MenuOpen()) {
                    Press(Key::Escape);
                    run(dt);
                    Release(Key::Escape);
                }
                CHECK(!rt.MenuOpen());

                run(0.5f);   // stand still
                Vec3 start = CharacterMotor::Feet(*cc);
                CHECK(cc->grounded);
                CHECK_NEAR(start.y, 0.0f, 0.02f);

                Press(Key::W);
                run(0.7f);
                Release(Key::W);
                run(0.5f);
                Vec3 walked = CharacterMotor::Feet(*cc);
                float dx = walked.x - start.x, dz = walked.z - start.z;
                float dist = std::sqrt(dx * dx + dz * dz);
                CHECK(dist > 2.0f && dist < 4.0f);   // 4.5 m/s for 0.7 s, plus accel/decel
                if (std::string(t) == "first_person") CHECK(dz < -2.0f);   // yaw 0 faces -Z
                CHECK(cc->grounded);
                CHECK(Length(cc->velocity) < 0.05f);
                CHECK_NEAR(walked.y, 0.0f, 0.02f);

                highest = -1e9f;
                Press(Key::Space);
                run(0.6f);   // hold through the rise for a full-height jump
                Release(Key::Space);
                run(1.4f);
                CHECK_NEAR(highest, cc->jumpHeight, 0.08f);
                CHECK(cc->grounded);
                CHECK_NEAR(CharacterMotor::Feet(*cc).y, 0.0f, 0.02f);
                CHECK(lowest > -0.05f);   // never sank into the platform

                rt.Stop();
                Input::Reset();
                ++played;
            }
        }
        if (played) break;
    }
    CHECK(played == 6);
}
