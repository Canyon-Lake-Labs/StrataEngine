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
