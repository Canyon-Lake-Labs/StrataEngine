// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Editor/EditorApp.h"
#include "Core/Log.h"
#include "Assets/ProjectBuild.h"
#include <cstring>

int main(int argc, char** argv) {
    strata::Log::Initialize();
    for (int i = 1; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], "--export-templates")) {
            bool ok = strata::ExportTemplates(argv[i + 1]);
            strata::Log::Shutdown();
            return ok ? 0 : 1;
        }
    // Headless export: StrataEditor --export-project <file.strataproj> <destDir> [playerExe]
    for (int i = 1; i + 2 < argc; ++i)
        if (!std::strcmp(argv[i], "--export-project")) {
            strata::Project p;
            std::string err;
            int rc = 1;
            if (!strata::Project::Load(argv[i + 1], p, &err)) {
                STRATA_ERROR("Cannot load project: {}", err);
            } else {
                strata::fs::Path player = (i + 3 < argc) ? strata::fs::Path(argv[i + 3]) : strata::FindPlayerExecutable();
                auto r = strata::ExportStandalone(p, argv[i + 2], player);
                if (r.ok) { STRATA_INFO("Exported '{}' to {}", p.name, argv[i + 2]); rc = 0; }
                else STRATA_ERROR("Export failed: {}", r.error);
            }
            strata::Log::Shutdown();
            return rc;
        }
#ifdef __EMSCRIPTEN__
    static strata::EditorApp app;   // the browser main loop keeps running after main() unwinds
#else
    strata::EditorApp app;
#endif
    int rc = app.Run(argc, argv);
    strata::Log::Shutdown();
    return rc;
}
