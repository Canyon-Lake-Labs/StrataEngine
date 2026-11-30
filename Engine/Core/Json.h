// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"
#include "third_party/json/json.hpp"

namespace strata {

using Json = nlohmann::json;

inline Json ToJson(const Vec3& v) { return Json::array({v.x, v.y, v.z}); }
inline Json ToJson(const Vec2& v) { return Json::array({v.x, v.y}); }

inline Vec3 GetVec3(const Json& j, const char* key, const Vec3& def = Vec3()) {
    auto it = j.find(key);
    if (it == j.end() || !it->is_array() || it->size() < 3) return def;
    return {(*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>()};
}

template <typename T>
inline T GetOr(const Json& j, const char* key, const T& def) {
    auto it = j.find(key);
    if (it == j.end() || it->is_null()) return def;
    try { return it->get<T>(); } catch (...) { return def; }
}

} // namespace strata
