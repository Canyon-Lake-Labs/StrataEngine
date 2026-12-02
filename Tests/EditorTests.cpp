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
