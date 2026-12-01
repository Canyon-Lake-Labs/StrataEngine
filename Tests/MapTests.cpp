// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Map/Csg.h"
#include "Map/Fgd.h"
#include "Map/Vmf.h"
#include "Renderer/Mesh.h"
#include "Runtime/Runtime.h"
#include "Scene/Scene.h"

using namespace strata;

TEST(displacement_generates_heightfield_mesh) {
    DisplacementComponent d;
    d.resolution = 9;
    d.sizeX = 8.0f; d.sizeZ = 6.0f;
    d.EnsureMesh();
    CHECK(d.GetMesh() != nullptr);
    CHECK(d.GetMesh() && d.GetMesh()->Vertices().size() == 81);
    CHECK(d.GetMesh() && d.GetMesh()->Indices().size() == 8 * 8 * 6);
}

TEST(fgd_parses_point_and_solid_classes) {
    const char* fgd =
        "@PointClass base(Targetname, Angles) = light : \"A light entity.\"\n"
        "@SolidClass base(Targetname) = func_brush : \"A brush entity.\"\n";
    std::vector<FgdEntity> out;
    std::string err;
    CHECK(LoadFgdText(fgd, out, &err));
    CHECK(out.size() == 2);
    CHECK(out[0].classname == "light");
    CHECK(out[0].point);
    CHECK(out[1].classname == "func_brush");
    CHECK(out[1].solid);
}

TEST(csg_box_subtraction_volume) {
    AABB target(Vec3(0, 0, 0), Vec3(2, 2, 2));
    AABB cutter(Vec3(0.5f, 0.5f, 0.5f), Vec3(1.5f, 1.5f, 1.5f));
    auto pieces = csg::SubtractBox(target, cutter);
    CHECK(pieces.size() == 6);
    double volume = 0;
    for (const auto& p : pieces) volume += (p.max.x - p.min.x) * (p.max.y - p.min.y) * (p.max.z - p.min.z);
    CHECK_NEAR(volume, 7.0, 1e-3);
}

TEST(csg_box_containment_and_miss) {
    AABB target(Vec3(0, 0, 0), Vec3(2, 2, 2));
    auto empty = csg::SubtractBox(target, AABB(Vec3(-1, -1, -1), Vec3(3, 3, 3)));
    CHECK(empty.empty());
    auto miss = csg::SubtractBox(target, AABB(Vec3(5, 5, 5), Vec3(6, 6, 6)));
    CHECK(miss.size() == 1);
}

TEST(visgroups_hide_and_enumerate) {
    Scene s;
    auto* a = s.CreateObject("A");
    auto* b = s.CreateObject("B");
    a->visgroups = {"Lighting", "Detail"};
    b->visgroups = {"Lighting"};
    auto groups = s.AllVisgroups();
    CHECK(groups.size() == 2);
    CHECK(!s.IsVisgroupHidden(*a));
    s.SetVisgroupHidden("Lighting", true);
    CHECK(s.IsVisgroupHidden(*a));
    CHECK(s.IsVisgroupHidden(*b));
    s.SetVisgroupHidden("Lighting", false);
    CHECK(!s.IsVisgroupHidden(*a));
}

TEST(entity_io_trigger_disables_target) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* target = s.CreatePrimitive("cube", "Door");
    target->transform.position = Vec3(10, 10, 0);
    auto* trigger = s.CreatePrimitive("cube", "Trigger");
    trigger->transform.position = Vec3(0, 0, 0);
    trigger->transform.scale = Vec3(2, 2, 2);
    trigger->Get<BoxCollider>()->isTrigger = true;
    auto* io = trigger->Add<EntityIOComponent>();
    io->targetName = "Trigger";
    io->outputs.push_back({"OnStartTouch", "Door", "Disable", "", 0.0f, false});

    auto* ball = s.CreatePrimitive("sphere", "Ball");
    ball->transform.position = Vec3(0, 4, 0);
    ball->Add<Rigidbody>();

    Runtime runtime;
    runtime.Start(s);
    for (int i = 0; i < 120; ++i) runtime.Update(s.settings.fixedTimestep);
    CHECK(!target->active);
    runtime.Stop();
}

TEST(entity_io_use_key_fires_on_use_in_range) {
    Scene s;
    s.settings.floorEnabled = false;
    auto* cam = s.CreateObject("Cam");
    cam->Add<CameraComponent>()->primary = true;
    cam->transform.position = Vec3(0, 0, 0);
    auto* door = s.CreatePrimitive("cube", "Door");
    door->transform.position = Vec3(10, 10, 10);
    auto* button = s.CreatePrimitive("cube", "Button");
    auto* io = button->Add<EntityIOComponent>();
    io->trigger = false;
    io->interactable = true;
    io->useRange = 5.0f;
    io->outputs.push_back({"OnUse", "Door", "Disable", "", 0.0f, false});

    Runtime runtime;
    runtime.Start(s);
    Vec3 fwd = cam->transform.Forward();
    button->transform.position = fwd * 8.0f;   // out of range
    CHECK(!runtime.Use() && door->active);
    button->transform.position = fwd * 3.0f;   // in range
    CHECK(runtime.Use());
    CHECK(!door->active);
    runtime.Stop();
}

TEST(vmf_import_brush_light_and_spawn) {
    const char* vmf = R"VMF(
versioninfo { "editorversion" "400" "mapversion" "1" }
world {
    "id" "1"
    "classname" "worldspawn"
    solid {
        "id" "2"
        side { "id" "3" "plane" "(0 0 0) (0 64 0) (64 0 0)" "material" "DEV/DEV_MEASUREGENERIC01" }
        side { "id" "4" "plane" "(64 64 0) (64 0 64) (0 64 64)" "material" "DEV/DEV_MEASUREGENERIC01" }
        side { "id" "5" "plane" "(0 0 0) (0 0 64) (64 0 0)" "material" "DEV/DEV_MEASUREGENERIC01" }
        side { "id" "6" "plane" "(0 64 0) (64 64 0) (64 64 64)" "material" "DEV/DEV_MEASUREGENERIC01" }
        side { "id" "7" "plane" "(0 0 64) (64 0 64) (64 64 64)" "material" "DEV/DEV_MEASUREGENERIC01" }
        side { "id" "8" "plane" "(0 0 0) (64 0 0) (0 64 64)" "material" "DEV/DEV_MEASUREGENERIC01" }
    }
}
entity { "id" "9" "classname" "light" "origin" "0 32 0" "_light" "255 200 128 200" }
entity { "id" "10" "classname" "info_player_start" "origin" "0 0 0" "angles" "0 90 0" }
entity { "id" "11" "classname" "prop_physics" "origin" "32 0 0" "model" "models/props/crate.mdl" }
)VMF";
    Scene s;
    std::string err;
    CHECK(ImportVmfText(vmf, s, &err));
    CHECK(err.empty());
    CHECK(s.Find("Brush") != nullptr);
    CHECK(s.Find("Point Light") != nullptr);
    CHECK(s.Find("Player Start") != nullptr);
    CHECK(s.Find("Prop") != nullptr);
    auto* brush = s.Find("Brush");
    CHECK(brush && brush->Get<MeshRenderer>());
    CHECK(brush && brush->visgroups.size() == 1);
    auto* light = s.Find("Point Light");
    CHECK(light && light->Get<LightComponent>());
    if (light && light->Get<LightComponent>())
        CHECK_NEAR(light->Get<LightComponent>()->color.x, 1.0f, 0.01);
}
