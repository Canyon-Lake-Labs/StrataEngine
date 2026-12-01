// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Assets/AssetManager.h"
#include "Assets/ObjLoader.h"
#include "Assets/GltfLoader.h"
#include "Assets/Project.h"
#include "Core/FileSystem.h"
#include "Scripting/ScriptSystem.h"
#include "Scene/Scene.h"
#include "Runtime/SaveGame.h"

using namespace strata;

TEST(assets_obj_parse_quad_and_normals) {
    std::string obj = "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n";
    std::vector<Vertex> v; std::vector<uint32_t> i; std::string err;
    CHECK(ParseObj(obj, v, i, &err));
    CHECK(i.size() == 6);   // quad fan-triangulated
    CHECK(!v.empty() && std::fabs(std::fabs(v[0].normal.z) - 1) < 1e-4);
}

TEST(assets_obj_rejects_empty) {
    std::vector<Vertex> v; std::vector<uint32_t> i; std::string err;
    CHECK(!ParseObj("# nothing\n", v, i, &err));
}

TEST(assets_builtin_meshes) {
    auto& am = AssetManager::Get();
    for (const char* k : {"builtin:cube", "builtin:sphere", "builtin:cylinder", "builtin:plane",
                          "builtin:viewmodel_rifle", "builtin:viewmodel_physgun", "builtin:viewmodel_shotgun"}) {
        Mesh* m = am.GetMesh(k);
        CHECK(m != nullptr && !m->Indices().empty());
    }
}

TEST(assets_missing_mesh_falls_back) {
    Mesh* m = AssetManager::Get().GetMesh("does/not/exist.obj");
    CHECK(m != nullptr);
}

TEST(menu_script_builds_custom_shell) {
    Scene s;
    auto* obj = s.CreateObject("Game Menu");
    auto* menu = obj->Add<MenuComponent>();
    ScriptSystem sys;
    sys.Start(s);
    std::string err;
    CHECK(sys.RunString("Menu.setDefault(false)\nMenu.setTitle('CUSTOM')\nMenu.clear()\nMenu.addButton('Resume','resume')\nMenu.addButton('Quit','quit')", &err));
    CHECK(!menu->useDefault);
    CHECK(menu->title == "CUSTOM");
    CHECK(menu->buttons.size() == 2);
    CHECK(menu->buttons[0].action == "resume");
    CHECK(menu->buttons[1].label == "Quit");
}

TEST(assets_project_create_load) {
    fs::Path dir = fs::Path("/tmp") / "strata_test_proj";
    fs::RemoveRecursive(dir);
    fs::CreateDirectories(dir);
    Project p; std::string err;
    CHECK(Project::Create(dir, "Demo", p, &err));
    Project q;
    CHECK(Project::Load(p.file, q, &err));
    CHECK(q.name == "Demo");
    CHECK(fs::IsDirectory(dir / "Demo" / "Assets" / "Scenes") || fs::IsDirectory(p.root / "Assets" / "Scenes"));
    fs::RemoveRecursive(dir);
}

TEST(assets_classify) {
    CHECK(ClassifyAsset("a/b.strscene") == AssetKind::Scene);
    CHECK(ClassifyAsset("x.lua") == AssetKind::Script);
    CHECK(ClassifyAsset("x.gd") == AssetKind::Script);
    CHECK(ClassifyAsset("x.gds") == AssetKind::Script);
    CHECK(ClassifyAsset("x.obj") == AssetKind::Mesh);
}

TEST(scripting_runs_and_reports_errors) {
    ScriptSystem sys;
    std::string err;
    CHECK(sys.RunString("x = 1 + 2", &err));
    CHECK(sys.RunString("s = 'a' + 'b'", &err));   // GDScript-style string +
    CHECK(!sys.RunString("error('boom')", &err));
    CHECK(err.find("boom") != std::string::npos);
    CHECK(!sys.RunString("os.exit()", &err));   // os is removed
}

// ---- ProjectBuild ----
#include "Assets/ProjectBuild.h"

namespace {
struct TempProject {
    fs::Path base, exe;
    Project project;
    TempProject(const char* tag) {
        base = fs::Path("/tmp") / (std::string("strata_build_") + tag);
        fs::RemoveRecursive(base);
        std::string err;
        Project::Create(base, "Demo", project, &err);
        fs::WriteText(project.AssetsDir() / "Scripts" / "a.lua", "-- script\n");
        fs::WriteText(project.AssetsDir() / "Scenes" / "x.strscene", "{}");
        exe = base / "FakePlayer";
        fs::WriteText(exe, "#!/bin/sh\necho fake\n");
        fs::SetExecutable(exe);
    }
    ~TempProject() { fs::RemoveRecursive(base); }
};
}

TEST(build_export_copies_project_assets_player_launchers) {
    TempProject t("ok");
    fs::Path dest = t.base / "out";
    BuildResult r = ExportStandalone(t.project, dest, t.exe);
    CHECK(r.ok);
    CHECK(r.error.empty());
    CHECK(fs::IsFile(dest / "Demo.strataproj"));
    CHECK(fs::IsFile(dest / "Assets" / "Scripts" / "a.lua"));      // relative structure preserved
    CHECK(fs::IsFile(dest / "Assets" / "Scenes" / "x.strscene"));
    CHECK(fs::IsFile(dest / "FakePlayer"));
    CHECK(fs::ReadText(dest / "FakePlayer") == fs::ReadText(t.exe));
    std::string sh = fs::ReadText(dest / "run.sh");
    CHECK(sh.find("./FakePlayer") != std::string::npos && sh.find("Demo.strataproj") != std::string::npos);
    CHECK(sh.rfind("#!/bin/sh", 0) == 0);
    std::string bat = fs::ReadText(dest / "run.bat");
    CHECK(bat.find("\r\n") != std::string::npos);
    CHECK(bat.find("Linux player") != std::string::npos || bat.find("FakePlayer") != std::string::npos);
    // Exported project loads standalone, with no editor files involved.
    Project loaded; std::string err;
    CHECK(Project::Load(dest / "Demo.strataproj", loaded, &err));
    CHECK(loaded.name == "Demo");
#ifndef _WIN32
    CHECK(std::filesystem::status(dest / "run.sh").permissions() != std::filesystem::perms::none);
    CHECK((std::filesystem::status(dest / "run.sh").permissions() & std::filesystem::perms::owner_exec) != std::filesystem::perms::none);
    CHECK((std::filesystem::status(dest / "FakePlayer").permissions() & std::filesystem::perms::owner_exec) != std::filesystem::perms::none);
#endif
}

TEST(build_export_replaces_stale_assets) {
    TempProject t("stale");
    fs::Path dest = t.base / "out";
    CHECK(ExportStandalone(t.project, dest, t.exe).ok);
    fs::Remove(t.project.AssetsDir() / "Scripts" / "a.lua");
    CHECK(ExportStandalone(t.project, dest, t.exe).ok);
    CHECK(!fs::Exists(dest / "Assets" / "Scripts" / "a.lua"));
}

TEST(build_export_rejects_invalid_destination) {
    TempProject t("bad");
    BuildResult r = ExportStandalone(t.project, "", t.exe);
    CHECK(!r.ok && !r.error.empty());
    // destination is an existing file
    fs::WriteText(t.base / "afile", "x");
    r = ExportStandalone(t.project, t.base / "afile", t.exe);
    CHECK(!r.ok && r.error.find("file") != std::string::npos);
    // destination is the project root, or inside Assets
    CHECK(!ExportStandalone(t.project, t.project.root, t.exe).ok);
    CHECK(!ExportStandalone(t.project, t.project.AssetsDir() / "Out", t.exe).ok);
    CHECK(!fs::Exists(t.project.AssetsDir() / "Out"));
    // destination contains the project
    CHECK(!ExportStandalone(t.project, t.base, t.exe).ok);
}

TEST(build_export_rejects_missing_player_and_project) {
    TempProject t("noplayer");
    BuildResult r = ExportStandalone(t.project, t.base / "out", t.base / "nope");
    CHECK(!r.ok && r.error.find("player") != std::string::npos);
    CHECK(!fs::Exists(t.base / "out" / "Demo.strataproj"));
    CHECK(!ExportStandalone(Project(), t.base / "out", t.exe).ok);
}

TEST(assets_classify_prefab) {
    CHECK(ClassifyAsset("Assets/Prefabs/x.strprefab") == AssetKind::Prefab);
}

// --- .strweapon -------------------------------------------------------------
#include "Assets/WeaponAsset.h"
#include "Platform/Input.h"

static fs::Path WeaponTmp(const char* name) {
    fs::Path d = std::filesystem::temp_directory_path() / "strata_weapon_tests";
    std::filesystem::create_directories(d);
    return d / name;
}

TEST(weapon_asset_roundtrip) {
    WeaponComponent a;
    a.printName = "Test Cannon"; a.kind = WeaponKind::Projectile; a.slot = 4; a.pellets = 3;
    a.damage = 77.5f; a.clipSize = a.defaultClip = 5; a.viewModelOffset = {0.1f, -0.3f, 0.7f};
    ViewmodelStage st; st.name = "kick"; st.duration = 0.2f; a.fireStages.push_back(st);
    fs::Path f = WeaponTmp("cannon.strweapon");
    std::string err;
    CHECK(SaveWeaponAsset(f, a, &err));
    WeaponComponent b;
    CHECK(LoadWeaponAsset(f, b, &err));
    CHECK(b.printName == "Test Cannon");
    CHECK(b.kind == WeaponKind::Projectile);
    CHECK(b.slot == 4 && b.pellets == 3 && b.clipSize == 5 && b.ammoInClip == 5);
    CHECK_NEAR(b.damage, 77.5f, 1e-4);
    CHECK_NEAR(b.viewModelOffset.z, 0.7f, 1e-4);
    CHECK(b.fireStages.size() == 1 && b.fireStages[0].name == "kick");
    CHECK(ClassifyAsset(f) == AssetKind::Weapon);
}

TEST(weapon_asset_invalid_keeps_cached_values) {
    WeaponComponent w;
    w.printName = "Cached"; w.damage = 33.0f; w.weaponAssetPath = "Assets/Weapons/missing.strweapon";
    std::string err;
    CHECK(!ResolveWeaponAsset(w, &err));
    CHECK(w.printName == "Cached" && w.damage == 33.0f);
    fs::Path bad = WeaponTmp("bad.strweapon");
    fs::WriteText(bad, "{ not json");
    CHECK(!LoadWeaponAsset(bad, w, &err));
    fs::WriteText(bad, "{\"format\":\"strweapon\",\"version\":1,\"kind\":\"banana\"}");
    CHECK(!LoadWeaponAsset(bad, w, &err));
    fs::WriteText(bad, "{\"format\":\"other\"}");
    CHECK(!LoadWeaponAsset(bad, w, &err));
    CHECK(w.printName == "Cached" && w.damage == 33.0f);
}

TEST(weapon_component_old_scene_compat) {
    // A scene saved before weaponAsset existed has no such key.
    Json old = Json{{"printName", "Old"}, {"kind", 1}, {"damage", 5.0}};
    WeaponComponent w;
    w.FromJson(old);
    CHECK(w.weaponAssetPath.empty() && w.kind == WeaponKind::Projectile);
    WeaponComponent w2;
    w.weaponAssetPath = "Assets/Weapons/x.strweapon";
    w2.FromJson(w.ToJson());
    CHECK(w2.weaponAssetPath == "Assets/Weapons/x.strweapon");
}

TEST(weapon_template_assets_valid) {
    for (const char* base : {"Templates/Weapons", "../Templates/Weapons", "../../Templates/Weapons"}) {
        if (!fs::Exists(fs::Path(base) / "rifle.strweapon")) continue;
        struct E { const char* f; WeaponKind k; int slot; int pellets; } exp[] = {
            {"rifle.strweapon", WeaponKind::Hitscan, 1, 1},
            {"physgun.strweapon", WeaponKind::PhysicsGun, 2, 1},
            {"shotgun.strweapon", WeaponKind::Hitscan, 3, 8}};
        for (auto& e : exp) {
            WeaponComponent w; std::string err;
            CHECK(LoadWeaponAsset(fs::Path(base) / e.f, w, &err));
            CHECK(w.kind == e.k && w.slot == e.slot && w.pellets == e.pellets);
        }
        return;
    }
    CHECK(false);   // template weapons must be reachable from the test working directory
}

TEST(input_gameplay_gate) {
    Input::SetGameplayBlocked(true);
    CHECK(Input::GameplayBlocked());
    CHECK(!Input::IsKeyDown(Key::W) && !Input::IsMouseDown(MouseButton::Left) && !Input::AnyKeyDown());
    Input::SetGameplayBlocked(false);
    CHECK(!Input::GameplayBlocked());
}

#include "Editor/EditorApp.h"

TEST(weapon_templates_reference_assets) {
    for (const char* id : {"first_person", "test_chamber"}) {
        fs::Path dir = std::filesystem::temp_directory_path() / "strata_tpl_tests";
        std::filesystem::remove_all(dir);
        Project p; std::string err;
        CHECK(Project::Create(dir, id, p, &err));
        CHECK(PopulateTemplate(id, p, &err));
        for (const char* f : {"rifle", "physgun", "shotgun"})
            CHECK(fs::Exists(p.AssetsDir() / "Weapons" / (std::string(f) + ".strweapon")));
        Scene s;
        CHECK(s.Load((p.root / p.startScene).string(), &err));
        int n = 0;
        for (auto& o : s.Objects())
            for (auto& c : o->components)
                if (auto* w = dynamic_cast<WeaponComponent*>(c.get())) {
                    CHECK(w->weaponAssetPath.rfind("Assets/Weapons/", 0) == 0);
                    ++n;
                }
        CHECK(n == 3);
    }
}

TEST(script_physics_helpers_and_input_edges) {
    Scene s;
    auto* o = s.CreateObject("Body");
    auto* rb = o->Add<Rigidbody>();
    rb->mass = 2.0f;
    ScriptSystem sys;
    sys.Start(s);
    std::string err;
    CHECK(sys.RunString("local b = Scene.find('Body'); b:addImpulse(4,0,0); b:setAngularVelocity(0,90,0); b:setMass(4)", &err));
    CHECK(std::fabs(rb->velocity.x - 2.0f) < 1e-4f);
    CHECK(std::fabs(rb->angularVelocity.y - 90.0f) < 1e-4f);
    CHECK(std::fabs(rb->mass - 4.0f) < 1e-4f);
    CHECK(sys.RunString("assert(Input.mousePressed(0) == false and Input.keyReleased('space') == false)", &err));
    CHECK(sys.RunString("assert(Scene.lookRay(10) == nil)", &err));   // no camera/physics -> nil
}

TEST(script_timers_game_save_hud) {
    Scene s;
    ScriptSystem sys;
    sys.Start(s);
    std::string err;
    CHECK(sys.RunString("hits=0; ticks=0; Timer.after(0.5, function() hits = hits + 1 end);"
                        "tid = Timer.every(0.25, function() ticks = ticks + 1 end)", &err));
    for (int i = 0; i < 10; ++i) sys.Update(s, 0.1f);   // 1.0s
    CHECK(sys.RunString("assert(hits == 1, 'after fired once'); assert(ticks == 4, 'every fired ' .. ticks)", &err));
    CHECK(sys.RunString("Timer.cancel(tid)", &err));
    sys.Update(s, 1.0f);
    CHECK(sys.RunString("assert(ticks == 4)", &err));
    CHECK(sys.TimerCount() == 0);

    CHECK(sys.RunString("Save.set('coins', 7); Save.set('boss', true); Save.set('name', 'x')", &err));
    CHECK(sys.RunString("assert(Save.get('coins') == 7 and Save.get('boss') == true and Save.get('name') == 'x')", &err));
    CHECK(sys.RunString("assert(Save.get('missing', 42) == 42 and Save.has('coins') and not Save.has('nope'))", &err));
    SaveData sd;
    sd.scene = Json::object();
    sd.vars = sys.Vars();
    SaveData back;
    CHECK(SaveFromJson(SaveToJson(sd), back, &err));
    CHECK(back.vars.value("coins", 0) == 7);
    sys.Start(s);   // Start resets Lua, but vars live in C++
    CHECK(sys.RunString("assert(Save.get('coins') == 7)", &err));
    CHECK(!sys.RunString("Save.set('t', {})", &err));

    CHECK(sys.RunString("Game.loadScene('Assets/next.strscene'); Game.quit()", &err));
    std::string path;
    CHECK(sys.TakeSceneRequest(path) && path == "Assets/next.strscene");
    CHECK(sys.TakeQuitRequest() && !sys.TakeQuitRequest());

    CHECK(sys.RunString("Hud.text(1,2,'hi',20,1,0,0); Hud.rect(0,0,5,5); Hud.bar(0,0,100,10,2.0)", &err));
    sys.Update(s, 0.016f);   // queue is rebuilt each frame -> cleared before scripts run
    CHECK(sys.Hud().empty());
    CHECK(sys.RunString("Hud.text(1,2,'hi',20,1,0,0); Hud.bar(0,0,100,10,2.0)", &err));
    CHECK(sys.Hud().size() == 2 && sys.Hud()[1].frac == 1.0f && sys.Hud()[0].text == "hi");
}

TEST(assets_gltf_parse_embedded_triangle_with_node_transform) {
    std::string g = "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0,\"translation\":[0,0,5],\"scale\":[2,2,2]}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],\"buffers\":[{\"byteLength\":44,\"uri\":\"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAAAAABAAIAAAA=\"}],\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}]}";
    std::vector<Vertex> v; std::vector<uint32_t> i; std::string err;
    CHECK(ParseGltf(g, nullptr, "", v, i, &err));
    CHECK(v.size() == 3 && i.size() == 3);
    CHECK(std::fabs(v[1].position.x - 2.0f) < 1e-4 && std::fabs(v[1].position.z - 5.0f) < 1e-4);
    CHECK(std::fabs(std::fabs(v[0].normal.z) - 1) < 1e-4);   // generated normal
}

TEST(assets_gltf_rejects_garbage_and_bad_glb) {
    std::vector<Vertex> v; std::vector<uint32_t> i; std::string err;
    CHECK(!ParseGltf("{nope", nullptr, "", v, i, &err));
    CHECK(!ParseGltf("{\"asset\":{\"version\":\"1.0\"}}", nullptr, "", v, i, &err));
    CHECK(!ParseGlb({1, 2, 3}, v, i, &err));
}

// ---- Pak / CompileGame ----
#include "Core/Pak.h"
#include "Scripting/ScriptSystem.h"

TEST(pak_roundtrip_and_vfs_fallback) {
    fs::Path base = "/tmp/strata_pak_rt";
    fs::RemoveRecursive(base);
    fs::CreateDirectories(base);
    PakWriter w;
    std::string a = "hello", b(5000, 'x');
    w.Add("Assets/a.txt", a.data(), a.size());
    w.Add("Assets/b.bin", b.data(), b.size());
    std::string err;
    CHECK(w.Write(base / "t.pak", &err));
    auto pak = Pak::Open(base / "t.pak", &err);
    CHECK(pak != nullptr);
    std::vector<uint8_t> out;
    CHECK(pak->Has("Assets/a.txt") && pak->Read("Assets/b.bin", out) && out.size() == 5000);
    CHECK(!pak->Has("nope"));
    fs::MountPak(base / "game", pak);
    CHECK(fs::ReadText(base / "game" / "Assets" / "a.txt") == "hello");
    CHECK(fs::IsFile(base / "game" / "Assets" / "b.bin"));
    CHECK(!fs::IsFile(base / "game" / "Assets" / "missing"));
    fs::UnmountPak();
    CHECK(!fs::IsFile(base / "game" / "Assets" / "a.txt"));
    fs::WriteText(base / "bad.pak", "garbage");
    CHECK(Pak::Open(base / "bad.pak", &err) == nullptr);
    fs::RemoveRecursive(base);
}

TEST(build_compile_game_packs_assets_and_bytecode) {
    TempProject t("compile");
    fs::Path dest = t.base / "out";
    CompileInputs in;
    in.player = t.exe;
    t.project.build.executableName = "MyGame";
    CompileResult r = CompileGame(t.project, dest, in);
    CHECK(r.ok);
    CHECK(r.scriptsCompiled == 1);
    CHECK(fs::IsFile(dest / "MyGame") && fs::IsFile(dest / "MyGame.pak"));
    CHECK(!fs::Exists(dest / "Assets"));                          // nothing loose
    auto pak = Pak::Open(dest / "MyGame.pak");
    CHECK(pak != nullptr);
    std::vector<uint8_t> bc;
    CHECK(pak->Read("Assets/Scripts/a.lua", bc));
    CHECK(IsLuaBytecode(std::string(bc.begin(), bc.end())));
    CHECK(pak->Has("Demo.strataproj") && pak->Has("Assets/Scenes/x.strscene"));
    // Interpreted keeps source.
    t.project.build.backend = BuildSettings::Backend::Interpreted;
    CompileResult r2 = CompileGame(t.project, t.base / "out2", in);
    CHECK(r2.ok && r2.scriptsCompiled == 0);
    // Library mode needs launcher + library.
    t.project.build.output = BuildSettings::Output::Library;
    CHECK(!CompileGame(t.project, t.base / "out3", in).ok);
    in.launcher = t.exe;
    in.gameLib = t.exe;
    CompileResult r3 = CompileGame(t.project, t.base / "out3", in);
    CHECK(r3.ok && fs::IsFile(t.base / "out3" / "game.so"));
    // Unsafe destination is refused.
    CHECK(!CompileGame(t.project, t.project.root, in).ok);
}

TEST(script_bytecode_compiles_and_runs) {
    std::vector<uint8_t> bc;
    std::string err;
    CHECK(CompileScriptBytecode("x.lua", "x = 40 + 2", false, bc, &err));
    CHECK(IsLuaBytecode(std::string(bc.begin(), bc.end())));
    ScriptSystem sys;
    CHECK(sys.RunString(std::string(bc.begin(), bc.end()), &err));   // bytecode with embedded NULs
    CHECK(!CompileScriptBytecode("bad.lua", "x = = 1", false, bc, &err));
    CHECK(!err.empty());
}
