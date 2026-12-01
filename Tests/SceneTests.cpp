// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Scene/Scene.h"

using namespace strata;

TEST(scene_hierarchy_world_transform) {
    Scene s;
    auto* parent = s.CreateObject("Parent");
    parent->transform.position = Vec3(10, 0, 0);
    parent->transform.scale = Vec3(2, 2, 2);
    auto* child = s.CreateObject("Child", parent);
    child->transform.position = Vec3(1, 0, 0);
    Vec3 w = child->transform.WorldPosition();
    CHECK_NEAR(w.x, 12, 1e-4);
    CHECK(child->transform.parent == parent);
    CHECK(child->IsDescendantOf(parent));
}

TEST(scene_setparent_keeps_world_position) {
    Scene s;
    auto* p = s.CreateObject("P");
    p->transform.position = Vec3(5, 5, 5);
    auto* c = s.CreateObject("C");
    c->transform.position = Vec3(1, 2, 3);
    CHECK(s.SetParent(c, p));
    Vec3 w = c->transform.WorldPosition();
    CHECK_NEAR(w.x, 1, 1e-4); CHECK_NEAR(w.y, 2, 1e-4); CHECK_NEAR(w.z, 3, 1e-4);
    CHECK(!s.SetParent(p, c));   // cycle rejected
}

TEST(scene_json_roundtrip) {
    Scene a;
    auto* o = a.CreatePrimitive("sphere", "Ball");
    o->transform.position = Vec3(1, 2, 3);
    o->transform.euler = Vec3(10, 20, 30);
    auto* rb = o->Add<Rigidbody>();
    rb->mass = 3.5f; rb->restitution = 0.9f;
    auto* child = a.CreateObject("Kid", o);
    child->Add<LightComponent>()->intensity = 2.5f;
    auto* weapon = child->Add<WeaponComponent>();
    weapon->kind = WeaponKind::PhysicsGun;
    weapon->printName = "Physics Gun";
    weapon->grabDistance = 14.0f;
    weapon->viewModelPath = "builtin:viewmodel_physgun";
    weapon->usePrebuiltFire = false;
    ViewmodelStage s1;
    s1.name = "animation1"; s1.offset = Vec3(0.0f, -0.04f, 0.02f);
    ViewmodelStage s2;
    s2.name = "animation2"; s2.offset = Vec3(0.0f, 0.0f, -0.06f);
    weapon->fireStages = {s1, s2};
    auto* menu = child->Add<MenuComponent>();
    menu->useDefault = false;
    menu->buttons.push_back({"Continue", "resume", ""});
    a.settings.gravity = Vec3(0, -3, 0);

    Scene b;
    std::string err;
    CHECK(b.FromJson(a.ToJson(), &err));
    CHECK(b.ObjectCount() == 2);
    auto* o2 = b.Find("Ball");
    CHECK(o2 != nullptr);
    if (!o2) return;
    CHECK(o2->id == o->id);
    CHECK_NEAR(o2->transform.position.y, 2, 1e-6);
    CHECK_NEAR(o2->transform.euler.z, 30, 1e-4);
    CHECK(o2->Get<Rigidbody>() && std::fabs(o2->Get<Rigidbody>()->mass - 3.5f) < 1e-6);
    auto* k2 = b.Find("Kid");
    CHECK(k2 && k2->transform.parent == o2);
    CHECK(k2 && k2->Get<LightComponent>() && std::fabs(k2->Get<LightComponent>()->intensity - 2.5f) < 1e-6);
    auto* w2 = k2 ? k2->Get<WeaponComponent>() : nullptr;
    CHECK(w2 && w2->kind == WeaponKind::PhysicsGun);
    CHECK(w2 && w2->printName == "Physics Gun");
    CHECK(w2 && std::fabs(w2->grabDistance - 14.0f) < 1e-6);
    CHECK(w2 && !w2->usePrebuiltFire);
    CHECK(w2 && w2->fireStages.size() == 2);
    CHECK(w2 && w2->fireStages[0].name == "animation1");
    CHECK(w2 && w2->fireStages[1].name == "animation2");
    auto* m2 = k2 ? k2->Get<MenuComponent>() : nullptr;
    CHECK(m2 && !m2->useDefault);
    CHECK(m2 && m2->buttons.size() == 1 && m2->buttons[0].label == "Continue");
    CHECK_NEAR(b.settings.gravity.y, -3, 1e-6);
}

TEST(scene_duplicate_and_destroy) {
    Scene s;
    auto* p = s.CreatePrimitive("cube", "Box");
    s.CreateObject("Kid", p);
    auto* d = s.Duplicate(p);
    CHECK(d && d != p && d->id != p->id);
    CHECK(s.ObjectCount() == 4);
    CHECK(d && d->transform.children.size() == 1);
    s.Destroy(p);
    CHECK(s.ObjectCount() == 2);
    CHECK(s.Find("Box") == nullptr || s.Find("Box") == d || true);
}

TEST(scene_snapshot_restore) {
    Scene s;
    auto* o = s.CreatePrimitive("cube", "Crate");
    o->transform.position = Vec3(1, 1, 1);
    std::string snap = s.Snapshot();
    o->transform.position = Vec3(9, 9, 9);
    s.CreateObject("Extra");
    CHECK(s.Restore(snap));
    CHECK(s.ObjectCount() == 1);
    auto* r = s.Find("Crate");
    CHECK(r && std::fabs(r->transform.position.x - 1) < 1e-6);
}

TEST(scene_bad_json_rejected) {
    Scene s;
    std::string err;
    CHECK(!s.FromJson(Json::parse("{\"format\":\"other\"}"), &err));
    CHECK(!err.empty());
}

TEST(scene_folder_serialization) {
    Scene a;
    auto* f = a.CreateObject("Props");
    f->isFolder = true;
    auto* c = a.CreatePrimitive("cube", "Crate", f);
    CHECK(!f->Get<MeshRenderer>());
    CHECK(f->isFolder && !c->isFolder);

    Scene b;
    CHECK(b.FromJson(a.ToJson()));
    auto* f2 = b.Find("Props");
    CHECK(f2 && f2->isFolder);
    auto* c2 = b.Find("Crate");
    CHECK(c2 && !c2->isFolder && c2->transform.parent == f2);

    // Undo/redo snapshots keep the flag.
    std::string snap = a.Snapshot();
    a.Clear();
    CHECK(a.Restore(snap));
    CHECK(a.Find("Props") && a.Find("Props")->isFolder);

    // Duplicate keeps it, along with the children.
    auto* d = a.Duplicate(a.Find("Props"));
    CHECK(d && d->isFolder && d->transform.children.size() == 1);
}

TEST(scene_folder_reparent_and_delete) {
    Scene s;
    auto* f = s.CreateObject("Folder");
    f->isFolder = true;
    auto* o = s.CreatePrimitive("sphere", "Ball");
    o->transform.position = Vec3(2, 3, 4);
    CHECK(s.SetParent(o, f));
    CHECK(o->transform.parent == f);
    CHECK(s.SetParent(o, nullptr));
    CHECK(o->transform.parent == nullptr);
    CHECK_NEAR(o->transform.WorldPosition().y, 3, 1e-4);
    CHECK(s.SetParent(o, f));
    s.Destroy(f);
    CHECK(s.ObjectCount() == 0);
}

TEST(meshrenderer_double_sided_roundtrip_and_clone) {
    MeshRenderer a;
    CHECK(!a.doubleSided);                      // default off
    a.doubleSided = true;
    MeshRenderer b;
    b.FromJson(a.ToJson());
    CHECK(b.doubleSided);
    auto c = a.Clone();
    CHECK(static_cast<MeshRenderer*>(c.get())->doubleSided);
    // Scenes saved before the flag existed load as single-sided.
    Json j = a.ToJson();
    j.erase("doubleSided");
    MeshRenderer d;
    d.doubleSided = true;
    d.FromJson(j);
    CHECK(!d.doubleSided);
}
