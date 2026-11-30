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
    for (const char* k : {"builtin:cube", "builtin:sphere", "builtin:cylinder", "builtin:plane"}) {
        Mesh* m = am.GetMesh(k);
        CHECK(m != nullptr && !m->Indices().empty());
    }
}

TEST(assets_missing_mesh_falls_back) {
    Mesh* m = AssetManager::Get().GetMesh("does/not/exist.obj");
    CHECK(m != nullptr);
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
    CHECK(ClassifyAsset("x.obj") == AssetKind::Mesh);
}

TEST(scripting_runs_and_reports_errors) {
    ScriptSystem sys;
    std::string err;
    CHECK(sys.RunString("x = 1 + 2", &err));
    CHECK(!sys.RunString("error('boom')", &err));
    CHECK(err.find("boom") != std::string::npos);
    CHECK(!sys.RunString("os.exit()", &err));   // os is removed
}
