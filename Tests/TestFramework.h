// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace strata_test {

struct TestCase { const char* name; std::function<void()> fn; };
std::vector<TestCase>& Registry();
int& Failures();

struct Registrar {
    Registrar(const char* n, std::function<void()> f) { Registry().push_back({n, std::move(f)}); }
};

} // namespace strata_test

#define TEST(name) \
    static void test_##name(); \
    static ::strata_test::Registrar reg_##name(#name, test_##name); \
    static void test_##name()

#define CHECK(cond) \
    do { if (!(cond)) { std::printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++::strata_test::Failures(); } } while (0)
#define CHECK_NEAR(a, b, eps) \
    do { double _a = (a), _b = (b); if (std::fabs(_a - _b) > (eps)) { \
        std::printf("    FAIL %s:%d: %s ~= %s (%g vs %g)\n", __FILE__, __LINE__, #a, #b, _a, _b); ++::strata_test::Failures(); } } while (0)
