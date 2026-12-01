// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Assets/Project.h"
#include "Core/FileSystem.h"
#include "Runtime/PlayerSettings.h"
#include "Runtime/PresentationConfig.h"
#include "Renderer/SceneRenderer.h"
#include "Runtime/SaveGame.h"
#include "Scene/Scene.h"
#include <filesystem>

using namespace strata;

namespace {
fs::Path FreshDir(const char* name) {
    fs::Path d = std::filesystem::temp_directory_path() / name;
    fs::RemoveRecursive(d);
    fs::CreateDirectories(d);
    return d;
}
}

// ---- presentation config ---------------------------------------------------

TEST(pres_defaults_are_sane) {
    PresentationConfig p;
    CHECK(p.splash.enabled);
    CHECK(p.splash.Total() > 0.0f);
    CHECK(p.menu.entries.size() == 7);
}

TEST(pres_json_round_trip) {
    PresentationConfig p;
    p.splash.hold = 2.5f;
    p.splash.year = "2031";
    p.menu.title = "My Game";
    p.menu.accentColor = "#112233";
    p.menu.chapters.push_back({"One", "Scenes/one.strscene"});
    p.menu.credits.push_back({"Team", {"A", "B"}});
    PresentationConfig q = PresentationConfig::FromJson(p.ToJson());
    CHECK_NEAR(q.splash.hold, 2.5f, 1e-4);
    CHECK(q.splash.year == "2031");
    CHECK(q.menu.title == "My Game");
    CHECK(q.menu.accentColor == "#112233");
    CHECK(q.menu.chapters.size() == 1 && q.menu.chapters[0].scene == "Scenes/one.strscene");
    CHECK(q.menu.credits.size() == 1 && q.menu.credits[0].lines.size() == 2);
}

TEST(pres_empty_json_gives_defaults) {
    PresentationConfig q = PresentationConfig::FromJson(Json::object());
    CHECK(q.splash.enabled);
    CHECK(q.menu.entries.size() == 7);
}

TEST(pres_unknown_and_duplicate_entries_dropped) {
    Json j = Json::parse(R"({"menu":{"entries":[
        {"id":"quit"},{"id":"addons"},{"id":"quit"},{"id":"new_game","label":"Play"}]}})");
    PresentationConfig p = PresentationConfig::FromJson(j);
    CHECK(p.menu.entries.size() == 2);
    CHECK(p.menu.entries[0].id == MenuEntryId::Quit);
    CHECK(p.menu.entries[1].id == MenuEntryId::NewGame);
    CHECK(p.menu.entries[1].label == "Play");
}

TEST(pres_only_unknown_entries_fall_back_to_defaults) {
    Json j = Json::parse(R"({"menu":{"entries":[{"id":"addons"}]}})");
    CHECK(PresentationConfig::FromJson(j).menu.entries.size() == 7);
}

TEST(pres_bad_values_are_repaired) {
    Json j = Json::parse(R"({"menu":{"accentColor":"nope","musicVolume":9},
                             "splash":{"fadeIn":-4,"hold":99999}})");
    PresentationConfig p = PresentationConfig::FromJson(j);
    float c[3];
    CHECK(ParseHexColor(p.menu.accentColor, c));
    CHECK(p.menu.musicVolume <= 1.0f);
    CHECK(p.splash.fadeIn >= 0.0f);
    CHECK(p.splash.hold < 99999.0f);
}

TEST(pres_hex_color) {
    float c[3];
    CHECK(ParseHexColor("#FF8000", c));
    CHECK_NEAR(c[0], 1.0f, 1e-3);
    CHECK_NEAR(c[1], 128.0f / 255.0f, 1e-3);
    CHECK_NEAR(c[2], 0.0f, 1e-3);
    CHECK(!ParseHexColor("", c));
    CHECK(!ParseHexColor("#12", c));
    CHECK(!ParseHexColor("#GGGGGG", c));
}

TEST(pres_copyright_year_substitution) {
    SplashConfig s;
    s.copyright = "(c) {year} Foo";
    s.year = "2042";
    CHECK(s.CopyrightLine() == "(c) 2042 Foo");
}

TEST(pres_splash_alpha_curve) {
    SplashConfig s;
    s.fadeIn = 1; s.hold = 2; s.fadeOut = 1;
    CHECK_NEAR(SplashAlphaAt(s, 0.0f), 0.0f, 1e-4);
    CHECK_NEAR(SplashAlphaAt(s, 0.5f), 0.5f, 1e-3);
    CHECK_NEAR(SplashAlphaAt(s, 2.0f), 1.0f, 1e-4);
    CHECK_NEAR(SplashAlphaAt(s, 3.5f), 0.5f, 1e-3);
    CHECK_NEAR(SplashAlphaAt(s, 5.0f), 0.0f, 1e-4);
    CHECK_NEAR(SplashAlphaAt(s, -1.0f), 0.0f, 1e-4);
}

TEST(pres_visible_entries_follow_state) {
    MenuConfig m;
    auto has = [](const std::vector<MenuEntryConfig>& v, MenuEntryId id) {
        for (auto& e : v) if (e.id == id) return true;
        return false;
    };
    auto none = VisibleMenuEntries(m, false, false);
    CHECK(!has(none, MenuEntryId::Continue));
    CHECK(!has(none, MenuEntryId::Chapters));
    CHECK(has(none, MenuEntryId::NewGame));
    CHECK(has(none, MenuEntryId::Quit));
    auto all = VisibleMenuEntries(m, true, true);
    CHECK(has(all, MenuEntryId::Continue));
    CHECK(has(all, MenuEntryId::Chapters));
}

// ---- project integration ---------------------------------------------------

TEST(pres_project_backward_compatible_and_round_trip) {
    fs::Path dir = FreshDir("strata_pres_project");
    Project p; std::string err;
    CHECK(Project::Create(dir, "Demo", p, &err));
    CHECK(p.presentation.splash.enabled);   // no "presentation" key -> defaults
    p.presentation.menu.title = "Hello";
    p.presentation.splash.enabled = false;
    CHECK(p.Save(&err));
    Project q;
    CHECK(Project::Load(p.file, q, &err));
    CHECK(q.presentation.menu.title == "Hello");
    CHECK(!q.presentation.splash.enabled);
    fs::RemoveRecursive(dir);
}

// ---- save game -------------------------------------------------------------

TEST(save_sanitize_and_paths) {
    CHECK(SanitizeSaveName("My Save.1") == "My_Save_1");
    CHECK(SanitizeSaveName("../../etc/passwd").find('/') == std::string::npos);
    CHECK(SanitizeSaveName("").size() > 0);
    CHECK(SanitizeSaveName(std::string(200, 'a')).size() <= 48);
    fs::Path d = "/x/Saves";
    CHECK(SavePathFor(d, "a").extension() == ".strsave");
    CHECK(SavesDirectory("/proj").filename() == "Saves");
}

TEST(save_unique_stem) {
    fs::Path d = FreshDir("strata_save_unique");
    CHECK(UniqueSaveStem(d, "slot") == "slot");
    fs::WriteText(SavePathFor(d, "slot"), "{}");
    CHECK(UniqueSaveStem(d, "slot") == "slot_2");
    fs::WriteText(SavePathFor(d, "slot_2"), "{}");
    CHECK(UniqueSaveStem(d, "slot") == "slot_3");
    fs::RemoveRecursive(d);
}

static SaveData MakeSave(const char* name, int64_t ts) {
    SaveData s;
    s.name = name; s.timestamp = ts; s.projectName = "Demo"; s.engineVersion = "0.3.0";
    s.scenePath = "Scenes/a.strscene"; s.sceneName = "A";
    s.scene = Json{{"name", "A"}, {"objects", Json::array()}};
    s.hasPlayer = true; s.playerPosition = Vec3(1, 2, 3); s.playerEuler = Vec3(0, 90, 0);
    return s;
}

TEST(save_json_round_trip) {
    SaveData a = MakeSave("Slot", 1234567), b; std::string err;
    CHECK(SaveFromJson(SaveToJson(a), b, &err));
    CHECK(b.name == "Slot" && b.timestamp == 1234567 && b.scenePath == a.scenePath);
    CHECK(b.hasPlayer && !b.hasCamera);
    CHECK_NEAR(b.playerPosition.y, 2.0f, 1e-5);
    CHECK_NEAR(b.playerEuler.y, 90.0f, 1e-5);
}

TEST(save_rejects_bad_documents) {
    SaveData out; std::string err;
    CHECK(!SaveFromJson(Json::object(), out, &err));
    CHECK(!err.empty());
    Json j = SaveToJson(MakeSave("x", 1));
    j["version"] = 9999;
    CHECK(!SaveFromJson(j, out, &err));
    Json k = SaveToJson(MakeSave("x", 1));
    k.erase("scene");
    CHECK(!SaveFromJson(k, out, &err));
}

TEST(save_write_read_list_delete) {
    fs::Path d = FreshDir("strata_save_list");
    std::string err;
    CHECK(WriteSave(SavePathFor(d, "old"), MakeSave("Old", 100), &err));
    CHECK(WriteSave(SavePathFor(d, "new"), MakeSave("New", 900), &err));
    fs::WriteText(SavePathFor(d, "broken"), "{ not json");
    fs::WriteText(d / "notes.txt", "ignore me");

    SaveData r;
    CHECK(ReadSave(SavePathFor(d, "new"), r, &err));
    CHECK(r.name == "New");

    auto list = ListSaves(d);
    CHECK(list.size() == 3);                       // txt ignored, broken included
    int invalid = 0;
    for (auto& i : list) if (!i.valid) { invalid++; CHECK(!i.error.empty()); }
    CHECK(invalid == 1);
    const SaveInfo* n = NewestValidSave(list);
    CHECK(n && n->name == "New");

    CHECK(!DeleteSave(d / "notes.txt", &err));      // refuses non-saves
    CHECK(std::filesystem::exists(d / "notes.txt"));
    CHECK(DeleteSave(SavePathFor(d, "new"), &err));
    auto afterDelete = ListSaves(d);
    n = NewestValidSave(afterDelete);
    CHECK(n && n->name == "Old");
    fs::RemoveRecursive(d);
}

TEST(save_read_missing_reports_error) {
    SaveData r; std::string err;
    CHECK(!ReadSave("/nonexistent/none.strsave", r, &err));
    CHECK(!err.empty());
    CHECK(ListSaves("/nonexistent/dir").empty());
    CHECK(NewestValidSave({}) == nullptr);
}

TEST(save_capture_apply_restores_player_pose) {
    Scene scene;
    GameObject* pl = scene.CreateObject("Player");
    pl->transform.position = Vec3(4, 5, 6);
    pl->transform.euler = Vec3(0, 45, 0);
    scene.CreateObject("Crate");
    SaveData s = CaptureSave(scene, "Q", "Demo", "Scenes/a.strscene");
    CHECK(s.hasPlayer);
    CHECK(s.scenePath == "Scenes/a.strscene");

    pl->transform.position = Vec3(0, 0, 0);
    std::string err;
    CHECK(ApplySave(scene, s, &err));
    GameObject* p2 = scene.Find("Player");
    CHECK(p2 != nullptr);
    CHECK(p2 && std::fabs(p2->transform.position.x - 4.0f) < 1e-4);
    CHECK(scene.Find("Crate") != nullptr);
}

TEST(save_timestamp_format) {
    std::string t = FormatSaveTimestamp(1700000000);
    CHECK(t.size() == 16 && t[4] == '-' && t[10] == ' ' && t[13] == ':');
}

// ---- player settings -------------------------------------------------------

TEST(settings_round_trip_and_clamp) {
    PlayerSettings s;
    s.bloom = false; s.fullscreen = true; s.masterVolume = 7.0f; s.mouseSensitivity = -3.0f;
    s.Clamp();
    CHECK(s.masterVolume <= 1.0f);
    CHECK(s.mouseSensitivity > 0.0f);
    PlayerSettings q = PlayerSettings::FromJson(s.ToJson());
    CHECK(!q.bloom && q.fullscreen && q.shadows);

    fs::Path d = FreshDir("strata_settings");
    std::string err;
    CHECK(SavePlayerSettings(d / "s.json", s, &err));
    PlayerSettings r = LoadPlayerSettings(d / "s.json");
    CHECK(!r.bloom && r.fullscreen);
    PlayerSettings def = LoadPlayerSettings(d / "missing.json");
    CHECK(def.bloom && !def.fullscreen);
    fs::RemoveRecursive(d);
}

TEST(settings_apply_to_render_settings) {
    PlayerSettings s;
    s.shadows = false; s.bloom = false; s.fxaa = false; s.ssao = false; s.fog = false;
    RenderSettings rs;
    s.ApplyTo(rs);
    CHECK(!rs.shadows && !rs.bloom && !rs.fxaa && !rs.ssao && !rs.fog);
}

TEST(settings_quality_preset_changes_wired_settings) {
    PlayerSettings s;
    s.ApplyQualityPreset(0);   // Very Low
    CHECK(s.shadowResolution == 512);
    CHECK(!s.ssao);
    s.ApplyQualityPreset(4);   // Ultra
    CHECK(s.shadowResolution == 4096);
    CHECK(s.softShadows);
    RenderSettings rs;
    s.ApplyTo(rs);
    CHECK(rs.shadowResolution == 4096);
    PlayerSettings q = PlayerSettings::FromJson(s.ToJson());
    CHECK(q.quality == 4 && q.shadowResolution == 4096);
}

TEST(render_quality_presets_are_distinct) {
    RenderSettings low, ultra;
    ApplyRenderQuality(low, RenderQuality::VeryLow);
    ApplyRenderQuality(ultra, RenderQuality::Ultra);
    CHECK(low.shadowResolution < ultra.shadowResolution);
    CHECK(!low.ssao && ultra.ssao);
    CHECK(low.shadowResolution >= 256 && ultra.shadowResolution <= 4096);
}
