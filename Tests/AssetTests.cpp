// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Assets/AssetManager.h"
#include "Assets/ObjLoader.h"
#include "Assets/Project.h"
#include "Core/FileSystem.h"
#include "Scripting/ScriptSystem.h"
#include "Scene/Scene.h"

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
