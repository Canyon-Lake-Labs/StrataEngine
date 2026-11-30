// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Map/Csg.h"
#include <algorithm>

namespace strata::csg {

namespace {
bool Overlaps(const AABB& a, const AABB& b) {
    return a.min.x < b.max.x && a.max.x > b.min.x &&
           a.min.y < b.max.y && a.max.y > b.min.y &&
           a.min.z < b.max.z && a.max.z > b.min.z;
}
AABB Make(const Vec3& mn, const Vec3& mx) {
    return AABB(mn, mx);
}
bool NonEmpty(const AABB& b) {
    return b.max.x - b.min.x > 1e-4f && b.max.y - b.min.y > 1e-4f && b.max.z - b.min.z > 1e-4f;
}
} // namespace

std::vector<AABB> SubtractBox(const AABB& target, const AABB& cutter) {
    if (!target.Valid() || !cutter.Valid() || !Overlaps(target, cutter))
        return {target};

    const float ix0 = std::max(target.min.x, cutter.min.x);
    const float ix1 = std::min(target.max.x, cutter.max.x);
    const float iy0 = std::max(target.min.y, cutter.min.y);
    const float iy1 = std::min(target.max.y, cutter.max.y);
    // Cutter boundaries clipped to the target.
    const float lx = Clamp(cutter.min.x, target.min.x, target.max.x);
    const float rx = Clamp(cutter.max.x, target.min.x, target.max.x);
    const float ly = Clamp(cutter.min.y, target.min.y, target.max.y);
    const float ry = Clamp(cutter.max.y, target.min.y, target.max.y);
    const float lz = Clamp(cutter.min.z, target.min.z, target.max.z);
    const float rz = Clamp(cutter.max.z, target.min.z, target.max.z);

    std::vector<AABB> out;
    auto add = [&](const Vec3& a, const Vec3& b) {
        AABB box = Make(Min(a, b), Max(a, b));
        if (NonEmpty(box)) out.push_back(box);
    };

    // Split the target into up to six non-overlapping slabs around the cutter.
    add(target.min, {lx, target.max.y, target.max.z});
    add({rx, target.min.y, target.min.z}, target.max);
    add({ix0, target.min.y, target.min.z}, {ix1, ly, target.max.z});
    add({ix0, ry, target.min.z}, {ix1, target.max.y, target.max.z});
    add({ix0, iy0, target.min.z}, {ix1, iy1, lz});
    add({ix0, iy0, rz}, {ix1, iy1, target.max.z});
    return out;
}

} // namespace strata::csg
