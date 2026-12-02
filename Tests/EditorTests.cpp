// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Editor/EditorPrefs.h"

using namespace strata;

TEST(EditorPrefsRoundTrip) {
    EditorPrefs p;
    p.theme = 2;
    p.accent[0] = 0.25f; p.accent[1] = 0.5f; p.accent[2] = 0.75f;
    p.hideTooltips = true; p.showFps = true; p.snapEnabled = true;
    p.snapStep = 0.25f; p.angleStep = 45.0f; p.arrowLookSpeed = 2.5f;
    p.showHierarchy = false; p.showBrowser = false; p.showViewportTools = false;
    EditorPrefs q = ParseEditorPrefs(SerializeEditorPrefs(p));
    CHECK(q.theme == 2);
    CHECK_NEAR(q.accent[0], 0.25f, 1e-5f);
    CHECK_NEAR(q.accent[2], 0.75f, 1e-5f);
    CHECK(q.hideTooltips && q.showFps && q.snapEnabled);
    CHECK_NEAR(q.snapStep, 0.25f, 1e-5f);
    CHECK_NEAR(q.angleStep, 45.0f, 1e-4f);
    CHECK_NEAR(q.arrowLookSpeed, 2.5f, 1e-5f);
    CHECK(!q.showHierarchy && q.showInspector && !q.showBrowser && !q.showViewportTools);
}

TEST(EditorPrefsLegacyFileLoads) {
    // 0.3.3 and earlier only wrote this one key.
    EditorPrefs p = ParseEditorPrefs("arrowLookSpeed=1.750000\n");
    CHECK_NEAR(p.arrowLookSpeed, 1.75f, 1e-5f);
    CHECK(p.theme == 0);
    CHECK(p.showHierarchy && p.showInspector);
}

TEST(EditorPrefsRejectsBadValues) {
    EditorPrefs p = ParseEditorPrefs("arrowLookSpeed=99\r\ntheme=7\naccentR=abc\nsnapStep=-1\nshowFps=maybe\nnokey\n=1\n");
    EditorPrefs d;
    CHECK_NEAR(p.arrowLookSpeed, d.arrowLookSpeed, 1e-6f);
    CHECK(p.theme == 0);
    CHECK_NEAR(p.accent[0], d.accent[0], 1e-6f);
    CHECK_NEAR(p.snapStep, d.snapStep, 1e-6f);
    CHECK(!p.showFps);
}

#include "Editor/EditorNotifications.h"

TEST(NotificationsExpireAndCollapse) {
    NotificationCenter nc;
    nc.Push(3, "low disk", 0.0);
    nc.Push(3, "low disk", 1.0);
    nc.Push(3, "low disk", 2.0);
    CHECK(nc.History().size() == 1);
    CHECK(nc.History()[0].text == "low disk  (x3)");
    CHECK(nc.Active(3.0).size() == 1);
    CHECK(nc.Active(10.0).empty());
    nc.Push(4, "boom", 11.0);
    CHECK(nc.Active(15.0).size() == 1);   // errors stay longer than warnings
    CHECK(nc.UnreadCount() == 2);
    nc.MarkAllRead();
    CHECK(nc.UnreadCount() == 0);
}

TEST(NotificationsHistoryIsCapped) {
    NotificationCenter nc;
    for (int i = 0; i < 500; ++i) nc.Push(2, "msg " + std::to_string(i), (double)i);
    CHECK(nc.History().size() == 200);
    CHECK(nc.History().back().text == "msg 499");
    CHECK(nc.Active(499.5, 3).size() == 3);   // 4 s TTL leaves 496..499, capped to 3
}

#include "Editor/EditorWorkspace.h"

TEST(WorkspacePresetsAreComplete) {
    const char* want[] = {"General","Level Design","Scripting","Animation","Materials","Lighting","UI Design","Physics","Debugging","Multiplayer"};
    CHECK(WorkspacePresets().size() == 10);
    for (const char* n : want) {
        const WorkspacePreset* p = FindWorkspacePreset(n);
        CHECK(p != nullptr);
        if (!p) continue;
        CHECK(p->left >= 0 && p->right >= 0 && p->left + p->right < 0.7f);   // viewport keeps >30% width
        CHECK(p->bottom >= 0 && p->bottom < 0.5f);
    }
    CHECK(FindWorkspacePreset("nope") == nullptr);
}

TEST(WorkspaceNamesAreSanitized) {
    CHECK(SanitizeWorkspaceName("  My Layout 2 ") == "My Layout 2");
    CHECK(SanitizeWorkspaceName("../../etc/passwd") == "etcpasswd");
    CHECK(SanitizeWorkspaceName("***").empty());
    CHECK(SanitizeWorkspaceName(std::string(100, 'a')).size() == 48);
}

TEST(EditorPrefsUiScaleAndWorkspace) {
    EditorPrefs p; p.uiScale = 1.5f; p.workspace = "Level Design";
    EditorPrefs q = ParseEditorPrefs(SerializeEditorPrefs(p));
    CHECK_NEAR(q.uiScale, 1.5f, 1e-5f);
    CHECK(q.workspace == "Level Design");
    EditorPrefs bad = ParseEditorPrefs("uiScale=9\nworkspace=\n");
    CHECK_NEAR(bad.uiScale, 1.0f, 1e-6f);
    CHECK(bad.workspace == "General");
}

#include "Editor/EditorShortcuts.h"

TEST(ShortcutTableIsSearchable) {
    const auto& t = EditorShortcuts();
    CHECK(t.size() > 15);
    for (const auto& s : t) CHECK(s.category && s.keys && s.action && *s.keys && *s.action);
    int undo = 0, ctrlS = 0;
    for (const auto& s : t) { if (ShortcutMatches(s, "UNDO")) ++undo; if (ShortcutMatches(s, "ctrl+s")) ++ctrlS; }
    CHECK(undo == 1);
    CHECK(ctrlS >= 1);
    CHECK(ShortcutMatches(t[0], ""));
    CHECK(!ShortcutMatches(t[0], "zzzz-no-such"));
}

TEST(ShortcutKeysAreUnique) {
    const auto& t = EditorShortcuts();
    for (size_t i = 0; i < t.size(); ++i)
        for (size_t j = i + 1; j < t.size(); ++j)
            CHECK(std::string(t[i].keys) != std::string(t[j].keys));
}

#include "Editor/EditorProfiler.h"
#include "Editor/EditorBuildLog.h"

TEST(FrameProfilerAveragesAndWraps) {
    FrameProfiler p;
    CHECK(p.Frames() == 0 && p.Average(PhaseTotal) == 0.0f);
    p.Record(PhaseRuntime, 1.0f); p.Record(PhaseRuntime, 1.0f); p.Record(PhaseViewport, 3.0f);
    p.EndFrame();
    CHECK_NEAR(p.Last(PhaseRuntime), 2.0f, 1e-5f);
    CHECK_NEAR(p.Last(PhaseTotal), 5.0f, 1e-5f);
    for (int i = 0; i < 1000; ++i) { p.Record(PhasePanels, (float)(i % 10)); p.EndFrame(); }
    CHECK(p.Frames() == FrameProfiler::kHistory);
    CHECK_NEAR(p.Max(PhasePanels), 9.0f, 1e-5f);
    CHECK_NEAR(p.Last(PhasePanels), 9.0f, 1e-5f);      // i = 999
    float buf[8];
    CHECK(p.Copy(PhasePanels, buf, 8) == 8);
    CHECK_NEAR(buf[7], 9.0f, 1e-5f);
    CHECK_NEAR(buf[0], 2.0f, 1e-5f);                   // i = 992
}

TEST(BuildLogSessionsNestAndTrackFailure) {
    BuildLog b;
    b.Add(2, "ignored: no session");
    CHECK(b.Lines().empty());
    CHECK(b.Begin("Export"));
    CHECK(!b.Begin("inner"));                          // nested join
    b.Add(2, "packing"); b.Add(4, "boom");
    b.End();
    CHECK(!b.Active() && b.Failed() && b.Lines().size() == 2 && b.Title() == "Export");
    CHECK(b.Begin("Compile"));
    CHECK(b.Lines().empty() && !b.Failed());
    b.End();
    b.Clear();
    CHECK(b.Title().empty());
}

#include "Editor/EditorActions.h"

TEST(EditorActionsAreUniqueAndSearchable) {
    const auto& t = EditorActions();
    CHECK(t.size() > 15);
    for (size_t i = 0; i < t.size(); ++i) {
        CHECK(*t[i].id && *t[i].title && *t[i].category);
        for (size_t j = i + 1; j < t.size(); ++j) CHECK(std::string(t[i].id) != std::string(t[j].id));
    }
    const EditorAction* save = FindEditorAction("file.save");
    CHECK(save != nullptr);
    CHECK(save && ActionMatches(*save, "SAVE") && ActionMatches(*save, "file") && ActionMatches(*save, ""));
    CHECK(save && !ActionMatches(*save, "zzzz"));
    CHECK(FindEditorAction("nope") == nullptr);
}

#include "Editor/ScriptTools.h"

TEST(LuaTokenizerClassifiesTokens) {
    std::string s = "local x = 12 -- hi\nprint(\"a--b\") --[[ long\ncomment ]] Input.keyDown";
    auto t = TokenizeLua(s);
    auto kind = [&](const char* w) { for (auto& k : t) if (s.compare(k.start, k.len, w) == 0) return k.kind; return TokKind::Punct; };
    CHECK(kind("local") == TokKind::Keyword);
    CHECK(kind("x") == TokKind::Ident);
    CHECK(kind("12") == TokKind::Number);
    CHECK(kind("print") == TokKind::Api);
    CHECK(kind("\"a--b\"") == TokKind::String);
    CHECK(kind("Input") == TokKind::Api);
    int comments = 0; for (auto& k : t) if (k.kind == TokKind::Comment) ++comments;
    CHECK(comments == 2);
    TokenizeLua("\"unterminated");        // must not hang or crash
    TokenizeLua("--[==[ never closed");
}

TEST(LuaFindReplaceAndNavigation) {
    std::string s = "local speed = 1\nfunction update(self, dt)\n  speed = speed + 1\nend\n-- speed\n";
    FindOptions w; w.wholeWord = true;
    CHECK(FindAll(s, "speed", w).size() == 4);
    CHECK(FindAll(s, "SPEED").size() == 4);
    FindOptions cs; cs.caseSensitive = true;
    CHECK(FindAll(s, "SPEED", cs).empty());
    int n = 0;
    std::string r = ReplaceAll(s, "speed", "v", w, &n);
    CHECK(n == 4 && r.find("speed") == std::string::npos);
    CHECK(FindDefinitionLine(s, "update") == 1);
    CHECK(FindDefinitionLine(s, "speed") == 0);
    CHECK(FindDefinitionLine(s, "nothing") == -1);
    CHECK(FindReferenceLines(s, "speed").size() == 2);   // comment line ignored; lines 0 and 2
    CHECK(WordAt("foo.bar", 5) == "bar");
}

TEST(LuaFoldAndFormat) {
    std::string s = "function f()\nif x then\nfoo()\nend\nend\n";
    auto f = FindFoldRegions(s);
    CHECK(f.size() == 2 && f[0].startLine == 0 && f[0].endLine == 4 && f[1].startLine == 1 && f[1].endLine == 3);
    std::string out = FormatLua("function f()\nif x then\nfoo()   \nelse\nbar()\nend\nend");
    CHECK(out == "function f()\n    if x then\n        foo()\n    else\n        bar()\n    end\nend\n");
    CHECK(FormatLua(out) == out);                       // idempotent
    CHECK(FormatLua("for i=1,3 do\nx()\nend\n") == "for i=1,3 do\n    x()\nend\n");
    CHECK(FormatLua("repeat\nx()\nuntil y\n") == "repeat\n    x()\nuntil y\n");
}

TEST(LuaDiagnostics) {
    Diagnostic d = ParseLuaError("chunk:12: unexpected symbol near 'x'");
    CHECK(d.line == 11 && d.error && d.message == "unexpected symbol near 'x'");
    CHECK(ParseLuaError("C:\\a\\b.lua:3: oops").line == 2);
    CHECK(ParseLuaError("no line here").line == -1);
    CHECK(!LintLua("function update(self, dt)\nlocal a = 1\nend\n").size());
    auto u = LintLua("function f()\nif x then\n  y()\n");
    CHECK(!u.empty() && u[0].error);
    auto g = LintLua("function update(self, dt)\n  count = 1\nend\n");
    CHECK(g.size() == 1 && !g[0].error && g[0].line == 1);
    CHECK(LintLua("local count = 0\nfunction update(self, dt)\n  count = count + 1\nend\n").empty());
}

TEST(LuaCompletion) {
    std::string s = "Input.ke";
    auto r = CompleteLua(s, (int)s.size());
    CHECK(r.replaceStart == 6 && r.items.size() == 3);
    for (auto& i : r.items) CHECK(i.label.rfind("key", 0) == 0);
    std::string o = "self:set";
    auto m = CompleteLua(o, (int)o.size());
    CHECK(!m.items.empty());
    std::string g = "Sce";
    auto gr = CompleteLua(g, 3);
    CHECK(!gr.items.empty() && gr.items[0].label == "Scene");
    std::string loc = "local myThing = 1\nmyT";
    auto lr = CompleteLua(loc, (int)loc.size());
    CHECK(!lr.items.empty() && lr.items[0].label == "myThing");
    CHECK(CompleteLua("", 0).items.empty());
}

TEST(LuaCatalogSnippetsTemplatesAreSane) {
    const auto& api = LuaApiCatalog();
    for (size_t i = 0; i < api.size(); ++i)
        for (size_t j = i + 1; j < api.size(); ++j)
            CHECK(!(std::string(api[i].owner) == api[j].owner && std::string(api[i].name) == api[j].name));
    for (const auto& s : LuaSnippets()) CHECK(*s.trigger && *s.body);
    CHECK(LuaTemplates().size() >= 4);
    for (const auto& t : LuaTemplates()) {
        CHECK(*t.id && *t.title);
        CHECK(FormatLua(t.body) == t.body);               // templates are already well-formatted
        for (auto& d : LintLua(t.body)) CHECK(!d.error);
    }
}

#include "Scripting/ScriptSystem.h"
#include "Components/Component.h"
#include "Core/FileSystem.h"
#include "Scene/Scene.h"

TEST(LuaBreakpointHitSnapshotsLocalsAndWatches) {
    fs::Path dir = fs::Path("/tmp") / "strata_bp_test";
    fs::CreateDirectories(dir);
    fs::Path file = dir / "bp.lua";
    fs::WriteText(file, "function update(self, dt)\n    local hp = 7\n    local name = 'orc'\n    hp = hp + 1\nend\n");
    Scene s;
    auto* o = s.CreateObject("Obj");
    auto* sc = o->Add<ScriptComponent>();
    sc->scriptPath = file.string();
    ScriptSystem sys;
    sys.SetBreakpoints({{file.string(), 4}});
    sys.SetWatches({"hp * 2", "missing.x"});
    sys.Start(s);
    sys.Update(s, 0.016f);
    ScriptSystem::BreakHit hit;
    CHECK(sys.TakeBreakHit(hit));
    CHECK(hit.line == 4);
    bool sawHp = false;
    for (auto& l : hit.locals) if (l.first == "hp" && l.second == "7") sawHp = true;
    CHECK(sawHp);
    CHECK(hit.watches.size() == 2);
    CHECK(hit.watches[0].second == "14");
    CHECK(hit.watches[1].second.rfind("<error", 0) == 0);
    CHECK(!sys.TakeBreakHit(hit));
    sys.SetBreakpoints({});
    sys.Update(s, 0.016f);
    CHECK(!sys.TakeBreakHit(hit));
    fs::RemoveRecursive(dir);
}

TEST(LuaHotReloadSwapsFunctionsAndKeepsData) {
    fs::Path dir = fs::Path("/tmp") / "strata_hot_test";
    fs::CreateDirectories(dir);
    fs::Path file = dir / "hot.lua";
    fs::WriteText(file, "count = 0\nfunction update(self, dt)\n    count = count + 1\nend\n");
    Scene s;
    auto* o = s.CreateObject("Obj");
    auto* sc = o->Add<ScriptComponent>();
    sc->scriptPath = file.string();
    ScriptSystem sys;
    sys.Start(s);
    sys.Update(s, 0.016f); sys.Update(s, 0.016f);
    // new version adds 10 per frame; a syntax error must leave the old code running
    fs::WriteText(file, "function update(self, dt)\n    count = count + 10\nend\n");
    CHECK(sys.ReloadScript(file.string()) == 1);
    sys.Update(s, 0.016f);
    fs::WriteText(file, "function update(self, dt) +++ end");
    CHECK(sys.ReloadScript(file.string()) == 0);
    sys.Update(s, 0.016f);
    CHECK(!sc->failed);
    fs::WriteText(file, "function update(self, dt)\n    Save.set(\"c\", count)\nend\n");
    CHECK(sys.ReloadScript(file.string()) == 1);
    sys.Update(s, 0.016f);
    CHECK(sys.Vars()["c"].get<double>() == 22);
    fs::RemoveRecursive(dir);
}

TEST(LuaEventsBusDeliversAndUnsubscribes) {
    fs::Path dir = fs::Path("/tmp") / "strata_events_test";
    fs::CreateDirectories(dir);
    fs::Path file = dir / "ev.lua";
    fs::WriteText(file,
        "total = 0\n"
        "function init(self)\n"
        "    local a = Events.on(\"hit\", function(n) total = total + n end)\n"
        "    Events.on(\"hit\", function(n) error(\"boom\") end)\n"
        "    Events.emit(\"hit\", 5)\n"
        "    Events.off(a)\n"
        "    local ran = Events.emit(\"hit\", 100)\n"
        "    Save.set(\"total\", total)\n"
        "    Save.set(\"ran\", ran)\n"
        "    Save.set(\"none\", Events.emit(\"nobody\"))\n"
        "end\n");
    Scene s;
    auto* o = s.CreateObject("Obj");
    auto* sc = o->Add<ScriptComponent>();
    sc->scriptPath = file.string();
    ScriptSystem sys;
    sys.Start(s);
    CHECK(!sc->failed);
    CHECK(sys.Vars()["total"].get<double>() == 5);
    CHECK(sys.Vars()["ran"].get<double>() == 1);
    CHECK(sys.Vars()["none"].get<double>() == 0);
    fs::RemoveRecursive(dir);
}

#include "Editor/ComponentTools.h"

TEST(ComponentSearchRanksAndUsesAliases) {
    auto all = SearchComponentTypes("");
    CHECK((int)all.size() == (int)ComponentType::Count);
    auto r = SearchComponentTypes("  LIGHT ");
    CHECK(!r.empty() && r[0] == ComponentType::Light);
    auto sound = SearchComponentTypes("sound");
    CHECK(!sound.empty() && sound[0] == ComponentType::AudioSource);
    auto col = SearchComponentTypes("collider");
    bool box = false, mesh = false;
    for (auto t : col) { box |= t == ComponentType::BoxCollider; mesh |= t == ComponentType::MeshCollider; }
    CHECK(box && mesh);
    CHECK(SearchComponentTypes("zzzz").empty());
}

TEST(ComponentCopyPasteResetAndPreset) {
    GameObject a(UUID::Generate(), "a"), b(UUID::Generate(), "b");
    auto* rb = static_cast<Rigidbody*>(a.Add(ComponentType::Rigidbody));
    rb->mass = 7.0f; rb->enabled = false;
    Json clip = CopyComponent(*rb);
    Component* pasted = PasteComponent(b, clip);
    CHECK(pasted && pasted->Type() == ComponentType::Rigidbody);
    CHECK_NEAR(static_cast<Rigidbody*>(pasted)->mass, 7.0f, 1e-5f);
    CHECK(!pasted->enabled);
    // Paste again replaces values rather than adding a second component.
    static_cast<Rigidbody*>(pasted)->mass = 1.0f;
    PasteComponent(b, clip);
    CHECK(b.components.size() == 1);
    CHECK_NEAR(static_cast<Rigidbody*>(b.components[0].get())->mass, 7.0f, 1e-5f);
    CHECK(PasteComponent(b, Json::object()) == nullptr);
    CHECK(PasteComponent(b, Json{{"type", "Nope"}, {"data", Json::object()}}) == nullptr);
    // Reset restores defaults but keeps enabled.
    CHECK(ResetComponent(b, b.components[0].get()));
    CHECK_NEAR(static_cast<Rigidbody*>(b.components[0].get())->mass, 1.0f, 1e-5f);
    CHECK(!b.components[0]->enabled);
    CHECK(b.components[0]->owner == &b);
    // Presets
    GameObject c(UUID::Generate(), "c");
    CHECK(ApplyComponentPreset(c, "physics-prop") == 3);
    CHECK(ApplyComponentPreset(c, "physics-prop") == 0);
    CHECK(c.Get(ComponentType::BoxCollider) != nullptr);
    GameObject s(UUID::Generate(), "sun");
    ApplyComponentPreset(s, "sun");
    CHECK(static_cast<LightComponent*>(s.Get(ComponentType::Light))->lightType == LightType::Directional);
}

TEST(ComponentValidationFindsProblems) {
    GameObject o(UUID::Generate(), "o");
    o.Add(ComponentType::Rigidbody);
    o.Add(ComponentType::Script);
    auto issues = ValidateComponents(o);
    bool noCollider = false, noScript = false;
    for (auto& i : issues) {
        if (i.type == ComponentType::Rigidbody && !i.error) noCollider = true;
        if (i.type == ComponentType::Script && i.error) noScript = true;
    }
    CHECK(noCollider && noScript);
    o.Add(ComponentType::BoxCollider);
    for (auto& i : ValidateComponents(o)) CHECK(!(i.type == ComponentType::Rigidbody));
    std::string why;
    GameObject p(UUID::Generate(), "p");
    p.Add(ComponentType::CharacterController);
    CHECK(!CanAddComponent(p, ComponentType::Rigidbody, &why) && !why.empty());
    CHECK(!CanAddComponent(p, ComponentType::CharacterController));
    CHECK(CanAddComponent(p, ComponentType::AudioSource));
}

#include "Renderer/RenderMath.h"
#include "Runtime/PlayerSettings.h"
#include "Renderer/SceneRenderer.h"
TEST(FrustumCullsSpheresAndBoxes) {
    Mat4 vp = Mat4::Perspective(1.0f, 1.0f, 0.1f, 100.0f) * Mat4::LookAt({0, 0, 0}, {0, 0, -1}, {0, 1, 0});
    Frustum f = Frustum::FromMatrix(vp);
    CHECK(FrustumIntersectsSphere(f, {0, 0, -10}, 1.0f));
    CHECK(!FrustumIntersectsSphere(f, {0, 0, 10}, 1.0f));      // behind
    CHECK(!FrustumIntersectsSphere(f, {0, 0, -200}, 1.0f));    // past far
    CHECK(!FrustumIntersectsSphere(f, {100, 0, -10}, 1.0f));   // far to the side
    CHECK(f.Intersects(AABB({-1, -1, -11}, {1, 1, -9})));
    CHECK(!f.Intersects(AABB({50, 50, -11}, {51, 51, -9})));
    CHECK(FrustumIntersectsTransformedAABB(f, AABB({-1, -1, -1}, {1, 1, 1}), Mat4::TRS({0, 0, -10}, Quat(), {1, 1, 1})));
    CHECK(FrustumIntersectsTransformedAABB(f, AABB(), Mat4()));   // invalid bounds never cull
}

TEST(ToneMapAndExposureMath) {
    for (ToneMapper t : {ToneMapper::ACES, ToneMapper::Reinhard, ToneMapper::Filmic, ToneMapper::Linear}) {
        CHECK_NEAR(ToneMapChannel(t, 0.0f), 0.0f, 0.01f);
        CHECK(ToneMapChannel(t, 100.0f) <= 1.0f);
        CHECK(ToneMapChannel(t, 1.0f) >= ToneMapChannel(t, 0.5f));
    }
    CHECK_NEAR(ToneMapChannel(ToneMapper::Reinhard, 1.0f), 0.5f, 1e-5f);
    CHECK_NEAR(ExposureFromEV(1.0f), 2.0f, 1e-5f);
    CHECK_NEAR(EVFromExposure(ExposureFromEV(-2.5f)), -2.5f, 1e-4f);
}

TEST(FogModesAndHeightFog) {
    CHECK_NEAR(FogFactor(FogMode::Exp, 0.1f, 0.0f), 0.0f, 1e-6f);
    CHECK(FogFactor(FogMode::Exp, 0.1f, 50.0f) > FogFactor(FogMode::Exp, 0.1f, 10.0f));
    CHECK_NEAR(FogFactor(FogMode::Linear, 0.01f, 50.0f), 0.5f, 1e-5f);
    CHECK(FogFactor(FogMode::Linear, 0.01f, 500.0f) <= 1.0f);
    CHECK(FogFactor(FogMode::Exp2, 0.1f, 2.0f) < FogFactor(FogMode::Exp, 0.1f, 2.0f));   // exp2 is clearer up close
    // Fog is thinner for a ray that climbs than for a level ray of the same length.
    CHECK(HeightFogFactor(0.1f, 0.2f, 0.0f, 20.0f, 30.0f) < HeightFogFactor(0.1f, 0.2f, 0.0f, 0.0f, 30.0f));
    CHECK_NEAR(HeightFogFactor(0.1f, 0.0f, 0.0f, 5.0f, 10.0f), FogFactor(FogMode::Exp, 0.1f, 10.0f), 1e-4f);
}

TEST(LodSelectionWithHysteresis) {
    std::vector<float> th = {0.5f, 0.2f, 0.05f};
    float fov = 1.0f, r = 1.0f;
    CHECK(SelectLod(2.0f, r, fov, th) == 0);
    CHECK(SelectLod(40.0f, r, fov, th) > SelectLod(5.0f, r, fov, th));
    CHECK(SelectLod(1000.0f, r, fov, th) == 2);
    CHECK(SelectLod(1000.0f, r, fov, th, -1, 0.1f, true) == -1);
    // At a boundary, the current level is kept inside the hysteresis band.
    float d = 2.0f * r / (0.2f * 2.0f * std::tan(fov * 0.5f));   // exactly 0.2 screen fraction
    int a = SelectLod(d * 1.03f, r, fov, th, 1);
    CHECK(a == 1);
}

TEST(PlayerSettingsToneMapperRoundTrip) {
    PlayerSettings s; s.toneMapper = 2;
    PlayerSettings r = PlayerSettings::FromJson(s.ToJson());
    CHECK(r.toneMapper == 2);
    RenderSettings rs; r.ApplyTo(rs);
    CHECK(rs.toneMapper == 2);
    Json j = s.ToJson(); j["toneMapper"] = 99;
    CHECK(PlayerSettings::FromJson(j).toneMapper == 3);   // clamped
    CHECK(PlayerSettings::FromJson(Json{{"format", "strataplayersettings"}}).toneMapper == 0);   // old files
}

// ---------------------------------------------------------------- Material & shader editor
#include "Renderer/MaterialAsset.h"
#include "Editor/ShaderTools.h"

TEST(MaterialAssetRoundTrip) {
    MaterialAsset a; a.name = "Mat";
    a.base.albedo = {0.1f, 0.2f, 0.3f}; a.base.metallic = 0.7f; a.base.normalMap = "n.png";
    MaterialParams v = a.base; v.roughness = 0.1f;
    a.AddVariantFrom("Shiny", v);
    MaterialAsset b = MaterialAssetFromJson(MaterialAssetToJson(a));
    CHECK(b.name == "Mat");
    CHECK_NEAR(b.base.albedo.y, 0.2f, 1e-5f);
    CHECK(b.base.normalMap == "n.png");
    CHECK(b.variants.size() == 1);
    CHECK_NEAR(b.Resolve(0).roughness, 0.1f, 1e-5f);
    CHECK_NEAR(b.Resolve(0).metallic, 0.7f, 1e-5f);   // inherited from base
    CHECK_NEAR(b.Resolve(-1).roughness, a.base.roughness, 1e-5f);
}

TEST(MaterialPresetsAndPreview) {
    CHECK(MaterialPresets().size() >= 10);
    auto p1 = RenderMaterialPreview(MaterialPresets()[1].params, 32);
    auto p2 = RenderMaterialPreview(MaterialPresets()[1].params, 32);
    CHECK(p1.size() == 32u * 32u * 4u);
    CHECK(p1 == p2);
    auto p3 = RenderMaterialPreview(MaterialPresets()[2].params, 32);
    CHECK(p1 != p3);
}

TEST(MaterialApplyToRenderer) {
    MaterialParams p; p.albedo = {1, 0, 0}; p.metallic = 0.5f; p.uvScale = 3;
    Material m; ApplyToMaterial(p, m);
    CHECK_NEAR(m.albedo.x, 1.0f, 1e-5f);
    CHECK_NEAR(m.metallic, 0.5f, 1e-5f);
    CHECK_NEAR(ParamsFromMaterial(m).uvScale, 3.0f, 1e-5f);
}

TEST(GlslTokenizerAndLint) {
    std::string src = "#version 330 core\nuniform float uK; // range 0 2\nvoid main() { float x = 1.0; }\n";
    auto t = TokenizeGlsl(src);
    CHECK(!t.empty());
    CHECK(t[0].kind == GlslKind::Preproc);
    bool sawType = false, sawNum = false;
    for (auto& k : t) { sawType |= k.kind == GlslKind::Type; sawNum |= k.kind == GlslKind::Number; }
    CHECK(sawType && sawNum);
    CHECK(LintGlsl(src).empty());
    auto bad = LintGlsl("#version 330 core\nvoid main() { \n");
    CHECK(!bad.empty());
    bool err = false; for (auto& d : bad) err |= d.error;
    CHECK(err);
}

TEST(GlslLogParsing) {
    auto a = ParseGlslLog("0(12) : error C0000: syntax error");
    CHECK(a.size() == 1 && a[0].line == 11 && a[0].error);
    auto b = ParseGlslLog("0:7(5): error: 'x' undeclared");
    CHECK(b.size() == 1 && b[0].line == 6);
    auto c = ParseGlslLog("ERROR: 0:3: 'y' : undeclared identifier");
    CHECK(c.size() == 1 && c[0].line == 2);
}

TEST(GlslUniformsAndTemplates) {
    auto u = ExtractUniforms("uniform float uA; // range 0.5 4\nuniform sampler2D tex;\nuniform mat4 m;\nuniform int n;\n");
    CHECK(u.size() == 2);
    CHECK(u[0].name == "uA");
    CHECK_NEAR(u[0].lo, 0.5f, 1e-5f);
    CHECK_NEAR(u[0].hi, 4.0f, 1e-5f);
    CHECK(ShaderTemplates().size() >= 5);
    for (const auto& t : ShaderTemplates()) {
        for (auto& d : LintGlsl(t.body)) CHECK(!d.error);
    }
    CHECK(std::string(ShaderPreviewVertexSource()).find("gl_VertexID") != std::string::npos);
}

#include "Animation/AnimationTools.h"
#include "Components/Component.h"

static AnimClip MakeMoveClip(const char* name, float len, float dx, bool loop) {
    AnimClip c; c.name = name; c.length = len; c.loop = loop; c.rootBone = "root";
    BoneTrack t; t.bone = "root";
    Keyframe a; a.time = 0; a.position = Vec3(0, 0, 0);
    Keyframe b; b.time = len; b.position = Vec3(dx, 0, 0);
    t.keys = {a, b};
    c.tracks.push_back(t);
    return c;
}

TEST(AnimSampleInterpolation) {
    AnimClip c = MakeMoveClip("m", 2.0f, 4.0f, false);
    CHECK_NEAR(SampleClip(c, 1.0f)["root"].position.x, 2.0f, 1e-4f);
    CHECK_NEAR(SampleClip(c, -5.0f)["root"].position.x, 0.0f, 1e-4f);
    CHECK_NEAR(SampleClip(c, 99.0f)["root"].position.x, 4.0f, 1e-4f);
    c.tracks[0].keys[0].interp = Interp::Step;
    CHECK_NEAR(SampleClip(c, 1.0f)["root"].position.x, 0.0f, 1e-4f);
    c.tracks[0].keys[0].interp = Interp::Smooth;
    CHECK_NEAR(SampleClip(c, 1.0f)["root"].position.x, 2.0f, 1e-3f);
    CHECK(SampleClip(c, 0.25f)["root"].position.x < 0.5f);
}

TEST(AnimBlendPoses) {
    Pose a, b;
    a["x"].position = Vec3(0, 0, 0); b["x"].position = Vec3(10, 0, 0);
    b["only"].position = Vec3(1, 2, 3);
    Pose m = BlendPoses(a, b, 0.25f);
    CHECK_NEAR(m["x"].position.x, 2.5f, 1e-4f);
    CHECK(m.count("only") == 1);
}

TEST(AnimEventsAndWrap) {
    AnimClip c = MakeMoveClip("m", 2.0f, 1.0f, true);
    c.events = {{0.5f, "a", ""}, {1.5f, "b", "x"}};
    CHECK(CollectEvents(c, 0.0f, 1.0f).size() == 1);
    CHECK(CollectEvents(c, 0.0f, 2.0f).size() == 2);
    auto w = CollectEvents(c, 1.8f, 0.6f);   // wrapped past the end
    CHECK(w.size() == 1 && w[0].name == "a");
    CHECK(CollectEvents(c, 0.5f, 0.5f).empty());
}

TEST(AnimRootMotion) {
    AnimClip c = MakeMoveClip("m", 2.0f, 4.0f, true);
    CHECK_NEAR(RootMotionDelta(c, 0.0f, 1.0f).x, 2.0f, 1e-3f);
    // wrap: 1.5 -> 2.0 (+1) then 0 -> 0.5 (+1)
    CHECK_NEAR(RootMotionDelta(c, 1.5f, 0.5f).x, 2.0f, 1e-3f);
    Pose p = SampleClip(c, 1.0f);
    p["root"].position.y = 3;
    StripRootMotion(p, "root");
    CHECK_NEAR(p["root"].position.x, 0.0f, 1e-5f);
    CHECK_NEAR(p["root"].position.y, 3.0f, 1e-5f);
}

TEST(AnimBlendSpaceWeights) {
    BlendSpace bs;
    bs.samples = {{0, 0, "idle"}, {1, 0, "walk"}, {3, 0, "run"}};
    auto w = BlendSpaceWeights(bs, 2.0f);
    float sum = 0; for (auto& p : w) sum += p.second;
    CHECK_NEAR(sum, 1.0f, 1e-4f);
    CHECK(w.size() == 2);
    auto lo = BlendSpaceWeights(bs, -4.0f);
    CHECK(lo.size() >= 1 && lo[0].first == 0);
    bs.is2D = true;
    bs.samples = {{0, 0, "a"}, {1, 0, "b"}, {0, 1, "c"}, {1, 1, "d"}};
    auto w2 = BlendSpaceWeights(bs, 0.3f, 0.4f);
    float s2 = 0; for (auto& p : w2) s2 += p.second;
    CHECK_NEAR(s2, 1.0f, 1e-4f);
    CHECK(BlendSpaceWeights(BlendSpace(), 0).empty());
}

TEST(AnimStateMachineTransitions) {
    AnimLibrary lib;
    lib.clips.push_back(MakeMoveClip("idle", 1.0f, 0.0f, true));
    lib.clips.push_back(MakeMoveClip("run", 1.0f, 2.0f, true));
    lib.clips.back().events = {{0.5f, "step", ""}};
    AnimStateMachine m; m.entry = "Idle";
    m.states = {{"Idle", "idle", false, 1.0f}, {"Run", "run", false, 1.0f}};
    Transition t; t.from = "Idle"; t.to = "Run"; t.duration = 0.2f;
    t.conditions = {{"speed", CondOp::Greater, 0.5f}};
    m.transitions.push_back(t);
    lib.machines.push_back(m);
    AnimMachineRuntime rt(&lib, &lib.machines[0]);
    CHECK(rt.current == "Idle");
    rt.Update(0.1f);
    CHECK(rt.current == "Idle");
    rt.SetParam("speed", 1.0f);
    rt.Update(0.05f);
    CHECK(rt.current == "Run" && rt.previous == "Idle");
    CHECK(rt.fade < 1.0f);
    rt.Update(0.5f);
    CHECK_NEAR(rt.fade, 1.0f, 1e-4f);
    CHECK(rt.CurrentPose().count("root") == 1);
    EvaluateCondition({"f", CondOp::False, 0}, rt.params);
    CHECK(EvaluateCondition({"speed", CondOp::Equal, 1.0f}, rt.params));
    CHECK(!EvaluateCondition({"speed", CondOp::Less, 1.0f}, rt.params));
}

TEST(AnimTwoBoneIK) {
    Vec3 nm, ne;
    SolveTwoBoneIK(Vec3(0, 0, 0), Vec3(1, 0, 0), Vec3(2, 0, 0), Vec3(1, 1, 0), Vec3(0, 0, 5), nm, ne);
    CHECK_NEAR(Length(ne - Vec3(1, 1, 0)), 0.0f, 1e-3f);
    CHECK_NEAR(Length(nm), 1.0f, 1e-3f);
    CHECK_NEAR(Length(ne - nm), 1.0f, 1e-3f);
    SolveTwoBoneIK(Vec3(0, 0, 0), Vec3(1, 0, 0), Vec3(2, 0, 0), Vec3(10, 0, 0), Vec3(0, 1, 0), nm, ne);
    CHECK_NEAR(Length(ne), 2.0f, 1e-3f);

    Skeleton sk;
    sk.bones = {{"a", -1, {}}, {"b", 0, {}}, {"c", 1, {}}};
    sk.bones[1].bind.position = Vec3(1, 0, 0);
    sk.bones[2].bind.position = Vec3(1, 0, 0);
    Pose p = sk.BindPose();
    CHECK(ApplyTwoBoneIK(sk, p, "a", "b", "c", Vec3(1, 1, 0), Vec3(0, 0, 5)));
    std::vector<Vec3> pos; std::vector<Quat> rot;
    sk.WorldTransforms(p, pos, rot);
    CHECK_NEAR(Length(pos[2] - Vec3(1, 1, 0)), 0.0f, 1e-2f);
    CHECK(!ApplyTwoBoneIK(sk, p, "a", "c", "b", Vec3(), Vec3()));
}

TEST(AnimRetarget) {
    Skeleton a, b;
    a.bones = {{"mixamorig:Hips", -1, {}}, {"mixamorig:Spine", 0, {}}};
    b.bones = {{"hips", -1, {}}, {"spine", 0, {}}, {"extra", 1, {}}};
    BoneMap m = AutoBoneMap(a, b);
    CHECK(m.size() == 2 && m["mixamorig:Hips"] == "hips");
    Pose src = a.BindPose();
    src["mixamorig:Spine"].rotation = Quat::FromAxisAngle(Vec3(0, 1, 0), 0.5f);
    src["mixamorig:Hips"].position = Vec3(0, 2, 0);
    Pose out = RetargetPose(src, a, b, m, 0.5f);
    CHECK(out.count("spine") == 1 && out.count("extra") == 0);
    CHECK_NEAR(out["hips"].position.y, 1.0f, 1e-4f);
    CHECK_NEAR(out["spine"].rotation.y, std::sin(0.25f), 1e-3f);
}

TEST(AnimLibraryJsonRoundTrip) {
    AnimLibrary lib; lib.name = "L";
    lib.clips.push_back(MakeMoveClip("run", 1.0f, 3.0f, true));
    lib.clips[0].events = {{0.4f, "step", "L"}};
    lib.clips[0].tracks[0].keys[0].interp = Interp::Smooth;
    lib.blendSpaces.push_back({"loco", true, "sx", "sy", {{0, 0, "idle"}, {1, 2, "run"}}});
    AnimStateMachine m; m.entry = "A"; m.params["speed"] = 2;
    m.states = {{"A", "run", false, 1.5f}};
    Transition t; t.from = "*"; t.to = "A"; t.hasExitTime = true; t.exitTime = 0.5f;
    t.conditions = {{"speed", CondOp::NotEqual, 3.0f}};
    m.transitions.push_back(t);
    lib.machines.push_back(m);
    AnimLibrary r = LibraryFromJson(LibraryToJson(lib));
    CHECK(r.name == "L" && r.clips.size() == 1 && r.blendSpaces.size() == 1 && r.machines.size() == 1);
    CHECK(r.clips[0].events.size() == 1 && r.clips[0].events[0].arg == "L");
    CHECK(r.clips[0].tracks[0].keys[0].interp == Interp::Smooth);
    CHECK(r.blendSpaces[0].is2D && r.blendSpaces[0].samples[1].y == 2.0f);
    CHECK(r.machines[0].transitions[0].conditions[0].op == CondOp::NotEqual);
    CHECK(r.machines[0].states[0].speed == 1.5f && r.machines[0].params["speed"] == 2.0f);
    AnimLibrary bad = LibraryFromJson(Json("junk"));
    CHECK(bad.clips.empty());
    AnimLibrary none;
    CHECK(!LoadAnimLibrary("/nonexistent/x.animlib", none));
}

TEST(AnimAnimatorBridge) {
    Animator a; a.loop = true; a.smooth = true;
    a.keys.push_back({0.0f, Vec3(0, 0, 0), Vec3(), Vec3(1, 1, 1)});
    a.keys.push_back({2.0f, Vec3(4, 0, 0), Vec3(), Vec3(1, 1, 1)});
    AnimClip c = ClipFromAnimator(a, "clip");
    CHECK_NEAR(c.length, 2.0f, 1e-4f);
    CHECK(c.tracks.size() == 1 && c.tracks[0].keys[0].interp == Interp::Smooth);
    Animator b;
    ApplyClipToAnimator(c, b);
    CHECK(b.keys.size() == 2 && b.loop && b.smooth);
    CHECK_NEAR(b.keys[1].position.x, 4.0f, 1e-5f);
}
