// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"
#include <vector>

namespace strata::csg {

// Axis-aligned box subtraction. The result is a non-overlapping set of boxes
// covering target - cutter. This is the editor's practical "carve" operation,
// not a general polygon/BSP CSG implementation.
std::vector<AABB> SubtractBox(const AABB& target, const AABB& cutter);

} // namespace strata::csg
