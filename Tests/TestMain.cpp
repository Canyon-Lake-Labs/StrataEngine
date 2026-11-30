// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "TestFramework.h"
#include "Assets/AssetManager.h"
#include "Core/Log.h"
#include <cstring>

namespace strata_test {
std::vector<TestCase>& Registry() { static std::vector<TestCase> r; return r; }
int& Failures() { static int f = 0; return f; }
}

int main(int argc, char** argv) {
    strata::AssetManager::Get().SetGpuEnabled(false);   // headless: no GL context
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int ran = 0, failedTests = 0;
    for (auto& t : strata_test::Registry()) {
        if (filter && !std::strstr(t.name, filter)) continue;
        int before = strata_test::Failures();
        t.fn();
        ++ran;
        bool ok = strata_test::Failures() == before;
        if (!ok) ++failedTests;
        std::printf("[%s] %s\n", ok ? " OK " : "FAIL", t.name);
    }
    std::printf("\n%d tests, %d failed, %d failed checks\n", ran, failedTests, strata_test::Failures());
    return failedTests == 0 ? 0 : 1;
}
