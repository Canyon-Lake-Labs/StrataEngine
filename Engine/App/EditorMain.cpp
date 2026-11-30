// Strata Engine - Canyon Lake Labs
#include "Editor/EditorApp.h"
#include "Core/Log.h"
#include <cstring>

int main(int argc, char** argv) {
    strata::Log::Initialize();
    for (int i = 1; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], "--export-templates")) {
            bool ok = strata::ExportTemplates(argv[i + 1]);
            strata::Log::Shutdown();
            return ok ? 0 : 1;
        }
    strata::EditorApp app;
    int rc = app.Run(argc, argv);
    strata::Log::Shutdown();
    return rc;
}
