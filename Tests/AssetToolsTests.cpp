// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Assets/AssetTools.h"
#include <filesystem>

using namespace strata;

namespace {
struct TmpProject {
    fs::Path root;
    TmpProject(const char* n) {
        root = std::filesystem::temp_directory_path() / (std::string("strata_assets_") + n);
        std::filesystem::remove_all(root);
        fs::CreateDirectories(root / "Assets");
    }
    ~TmpProject() { std::filesystem::remove_all(root); }
    void Put(const std::string& rel, const std::string& text) {
        fs::CreateDirectories((root / rel).parent_path());
        fs::WriteText(root / rel, text);
    }
};
const char* kTri = "v 0 0 0\nv 2 0 0\nv 0 3 1\nusemtl red\nf 1 2 3\n";
}

TEST(AssetClassifyExtendedTypes) {
    CHECK(ClassifyAssetType("a.GLB") == AssetType::Model);
    CHECK(ClassifyAssetType("a.gltf") == AssetType::Model);
    CHECK(ClassifyAssetType("f.ttf") == AssetType::Font);
    CHECK(ClassifyAssetType("m.ui.strataui") == AssetType::UI);
    CHECK(ClassifyAssetType("x.ogg") == AssetType::Audio);
    CHECK(ClassifyAssetType("x.xyz") == AssetType::Other);
}

TEST(AssetMetaRoundTrip) {
    TmpProject p("meta");
    p.Put("Assets/a.obj", kTri);
    AssetMeta m; m.favorite = true; m.tags = {"rock", "env"}; m.notes = "n"; m.import.scale = 2.5f; m.import.flipUV = true; m.importedHash = 123456789012345ull;
    CHECK(SaveMeta(p.root / "Assets/a.obj", m));
    AssetMeta r = LoadMeta(p.root / "Assets/a.obj");
    CHECK(r.favorite && r.tags.size() == 2 && r.notes == "n");
    CHECK_NEAR(r.import.scale, 2.5f, 1e-5f);
    CHECK(r.import.flipUV);
    CHECK(r.importedHash == 123456789012345ull);
}

TEST(AssetSearchAndFilters) {
    TmpProject p("search");
    p.Put("Assets/Models/rock.obj", kTri);
    p.Put("Assets/Models/tree.obj", std::string(kTri) + "# t\n");
    p.Put("Assets/Scripts/rock_ai.lua", "print(1)");
    AssetMeta fm; fm.favorite = true; fm.tags = {"nature"};
    SaveMeta(p.root / "Assets/Models/tree.obj", fm);
    AssetDatabase db; db.Scan(p.root);
    CHECK(db.Entries().size() == 3);              // .meta files are not entries
    AssetQuery q; q.text = "ROCK";
    CHECK(db.Search(q).size() == 2);
    q.types = {AssetType::Model};
    CHECK(db.Search(q).size() == 1);
    AssetQuery f; f.favoritesOnly = true;
    CHECK(db.Search(f).size() == 1 && db.Search(f)[0].name == "tree.obj");
    AssetQuery t; t.text = "nature";
    CHECK(db.Search(t).size() == 1);
    AssetQuery fo; fo.folder = "Assets/Models"; fo.recursive = false;
    CHECK(db.Search(fo).size() == 2);
    CHECK(db.Folders().size() >= 2);
}

TEST(AssetDependenciesMissingUnused) {
    TmpProject p("deps");
    p.Put("Assets/Models/a.obj", kTri);
    p.Put("Assets/Models/unused.obj", std::string(kTri) + "# x\n");
    p.Put("Assets/Scenes/s.strscene", R"({"mesh":"Assets/Models/a.obj","tex":"Assets/Textures/gone.png"})");
    AssetDatabase db; db.Scan(p.root);
    auto d = db.DependenciesOf("Assets/Scenes/s.strscene");
    CHECK(d.size() == 2);
    CHECK(db.DependentsOf("Assets/Models/a.obj").size() == 1);
    auto miss = db.FindMissing();
    CHECK(miss.size() == 1 && miss[0].message.find("gone.png") != std::string::npos);
    auto un = db.FindUnused();
    CHECK(un.size() == 1 && un[0] == "Assets/Models/unused.obj");
}

TEST(AssetDuplicatesAndValidation) {
    TmpProject p("dup");
    p.Put("Assets/a.obj", kTri);
    p.Put("Assets/b.obj", kTri);
    p.Put("Assets/bad.strscene", "{ not json");
    p.Put("Assets/fake.png", "this is not a png at all");
    p.Put("Assets/empty.wav", "");
    AssetDatabase db; db.Scan(p.root);
    auto dup = db.FindDuplicates();
    CHECK(dup.size() == 1 && dup[0].size() == 2);
    auto issues = db.Validate();
    bool bad = false, fake = false, empty = false;
    for (auto& i : issues) {
        if (i.ref == "Assets/bad.strscene" && i.error) bad = true;
        if (i.ref == "Assets/fake.png" && i.error) fake = true;
        if (i.ref == "Assets/empty.wav") empty = true;
    }
    CHECK(bad); CHECK(fake); CHECK(empty);
}

TEST(AssetBatchImportAvoidsOverwrite) {
    TmpProject p("import");
    TmpProject src("importsrc");
    src.Put("rock.obj", kTri);
    src.Put("note.xyz", "x");
    std::vector<std::string> srcs = {(src.root / "rock.obj").string(), (src.root / "note.xyz").string(), (src.root / "nope.png").string()};
    auto r1 = BatchImport(p.root, srcs);
    CHECK(r1.size() == 3 && r1[0].ok && !r1[1].ok && !r1[2].ok);
    CHECK(r1[0].ref == "Assets/Models/rock.obj");
    auto r2 = BatchImport(p.root, {srcs[0]});
    CHECK(r2[0].ok && r2[0].ref == "Assets/Models/rock_1.obj");
    CHECK(CollectImportable(src.root).size() == 1);
}

TEST(AssetReimportDetection) {
    TmpProject p("reimport");
    p.Put("Assets/Models/a.obj", kTri);
    AssetDatabase db; db.Scan(p.root);
    CHECK(db.NeedsReimport().empty());            // never imported: nothing to compare
    CHECK(db.MarkImported("Assets/Models/a.obj"));
    CHECK(db.NeedsReimport().empty());
    p.Put("Assets/Models/a.obj", std::string(kTri) + "v 9 9 9\n");
    CHECK(db.NeedsReimport().size() == 1);
    CHECK(db.MarkImported("Assets/Models/a.obj"));
    CHECK(db.NeedsReimport().empty());
}

TEST(AssetHistoryRecentUniqueCapped) {
    TmpProject p("hist");
    AssetHistory h;
    for (int i = 0; i < 30; ++i) h.Push("Assets/" + std::to_string(i));
    h.Push("Assets/25");
    CHECK(h.Recent().size() == 20);
    CHECK(h.Recent()[0] == "Assets/25");
    h.Save(p.root);
    AssetHistory g; g.Load(p.root);
    CHECK(g.Recent() == h.Recent());
}

TEST(ModelInspectObj) {
    ModelInfo m = InspectModelText("obj", kTri);
    CHECK(m.ok && m.vertices == 3 && m.triangles == 1 && m.materials == 1);
    CHECK_NEAR(m.boundsMax.x, 2.0f, 1e-5f);
    CHECK_NEAR(m.boundsMax.y, 3.0f, 1e-5f);
    CHECK(!InspectModelText("obj", "# nothing\n").ok);
}

TEST(ModelInspectGltfMaterialsSkinsAnimations) {
    const char* g = R"({
      "asset":{"version":"2.0"},
      "meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}],
      "accessors":[{"count":4,"min":[-1,0,-2],"max":[1,2,2]},{"count":6},{"count":2,"max":[1.5]}],
      "materials":[{"name":"Skin"},{}],
      "images":[{"uri":"tex.png"},{"uri":"data:image/png;base64,AAAA"}],
      "skins":[{"joints":[0,1,2]}],
      "animations":[{"name":"Walk","samplers":[{"input":2,"output":2}]}]})";
    ModelInfo m = InspectModelText("gltf", g);
    CHECK(m.ok && m.meshes == 1 && m.vertices == 4 && m.triangles == 2);
    CHECK(m.materials == 2 && m.materialNames[0] == "Skin");
    CHECK(m.textures == 2 && m.textureRefs[0] == "tex.png" && m.textureRefs[1] == "(embedded)");
    CHECK(m.skins == 1 && m.joints == 3);
    CHECK(m.animations == 1 && m.animationNames[0] == "Walk");
    CHECK_NEAR(m.animationDurations[0], 1.5f, 1e-5f);
    CHECK_NEAR(m.boundsMin.z, -2.0f, 1e-5f);
    CHECK(!InspectModelText("gltf", "{\"x\":1}").ok);
    CHECK(!InspectModelText("gltf", "garbage").ok);
}
