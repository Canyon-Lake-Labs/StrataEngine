// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Core/FileSystem.h"
#include "Scene/Prefab.h"

using namespace strata;

namespace {
GameObject* BuildSample(Scene& s) {
    auto* root = s.CreatePrimitive("cube", "Turret");
    root->transform.position = Vec3(4, 1, 2);
    root->Add<Rigidbody>()->mass = 7.0f;
    auto* barrel = s.CreateObject("Barrel", root);
    barrel->transform.position = Vec3(0, 0, 1);
    barrel->Add<LightComponent>()->intensity = 3.25f;
    auto* grp = s.CreateObject("Parts", root);
    grp->isFolder = true;
    s.CreateObject("Bolt", grp);
    return root;
}
}

TEST(prefab_roundtrip_new_ids_and_hierarchy) {
    Scene s;
    auto* root = BuildSample(s);
    Json p = PrefabToJson(s, root);
    CHECK(p["format"] == "strprefab");
    CHECK(p["version"] == kPrefabVersion);

    size_t before = s.ObjectCount();
    auto* inst = InstantiatePrefabJson(s, p);
    CHECK(inst != nullptr);
    if (!inst) return;
    CHECK(s.ObjectCount() == before * 2);
    CHECK(inst->id != root->id);
    CHECK(inst->transform.parent == nullptr);
    CHECK(inst->Get<Rigidbody>() && std::fabs(inst->Get<Rigidbody>()->mass - 7.0f) < 1e-6);
    CHECK(inst->transform.children.size() == 2);
    // The source tree must be untouched.
    CHECK(root->transform.children.size() == 2);
    // Every instanced object has an id distinct from every original.
    std::vector<GameObject*> stack{inst};
    while (!stack.empty()) {
        auto* o = stack.back(); stack.pop_back();
        for (auto* c : o->transform.children) stack.push_back(c);
        CHECK(s.FindById(o->id) == o);
        CHECK(!o->IsDescendantOf(root) && o != root);
    }
    GameObject* grp = nullptr;
    for (auto* c : inst->transform.children) if (c->isFolder) grp = c;
    CHECK(grp && grp->transform.children.size() == 1);
    GameObject* barrel = nullptr;
    for (auto* c : inst->transform.children) if (c->Get<LightComponent>()) barrel = c;
    CHECK(barrel && std::fabs(barrel->Get<LightComponent>()->intensity - 3.25f) < 1e-6);
}

TEST(prefab_file_roundtrip_into_other_scene) {
    fs::Path dir = fs::Path("/tmp") / "strata_prefab_test";
    fs::RemoveRecursive(dir);
    Scene a;
    auto* root = BuildSample(a);
    std::string file = (dir / "Prefabs" / "Turret.strprefab").string();
    std::string err;
    CHECK(SavePrefab(a, root, file, &err));
    CHECK(fs::Exists(file));

    Scene b;
    auto* parent = b.CreateObject("Holder");
    auto* inst = InstantiatePrefabFile(b, file, parent, &err);
    CHECK(inst != nullptr);
    CHECK(b.ObjectCount() == 1 + a.ObjectCount());
    CHECK(inst && inst->transform.parent == parent);
    CHECK(inst && inst->name == "Turret");
    fs::RemoveRecursive(dir);
}

TEST(prefab_rejects_bad_input) {
    Scene s;
    std::string err;
    CHECK(!InstantiatePrefabJson(s, Json::parse("{\"format\":\"strscene\"}"), nullptr, &err));
    CHECK(!err.empty());
    CHECK(!InstantiatePrefabJson(s, Json::parse("{\"format\":\"strprefab\",\"version\":1,\"objects\":[]}"), nullptr, &err));
    CHECK(!InstantiatePrefabJson(s, Json::parse("{\"format\":\"strprefab\",\"version\":99,\"objects\":[{}]}"), nullptr, &err));
    CHECK(!InstantiatePrefabFile(s, "/tmp/strata_no_such.strprefab", nullptr, &err));
    CHECK(s.ObjectCount() == 0);
}

TEST(prefab_sanitize_name) {
    CHECK(SanitizePrefabName("a/b:c") == "a_b_c");
    CHECK(SanitizePrefabName("") == "Prefab");
    CHECK(SanitizePrefabName("Ok Name") == "Ok Name");
}
