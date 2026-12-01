// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Core/UUID.h"
#include <random>
#include <mutex>
#include <cstdio>
#include <chrono>

namespace strata {

static std::mutex g_rngMutex;

UUID UUID::Generate() {
    static std::mt19937_64 rng([]{
        std::random_device rd;
        uint64_t seed = (uint64_t)rd() << 32 ^ (uint64_t)rd();
        seed ^= (uint64_t)std::chrono::high_resolution_clock::now().time_since_epoch().count();
        return seed;
    }());
    std::lock_guard<std::mutex> lock(g_rngMutex);
    uint64_t v = rng();
    // Avoid zero and make it look like a stable engine identifier.
    if (v == 0) v = 0x5354524154410001ull;
    return UUID(v);
}

UUID UUID::FromString(const std::string& s) {
    try { return UUID(std::stoull(s, nullptr, 16)); }
    catch (...) { return Invalid(); }
}

std::string UUID::ToString() const {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%016llx", (unsigned long long)m_value);
    return buf;
}

std::string GenerateShortID(size_t length) {
    static const char* chars = "0123456789abcdef";
    static std::mt19937 rng((unsigned)std::random_device{}());
    std::lock_guard<std::mutex> lock(g_rngMutex);
    std::string s;
    s.reserve(length);
    for (size_t i = 0; i < length; ++i) s += chars[rng() % 16];
    return s;
}

} // namespace strata
