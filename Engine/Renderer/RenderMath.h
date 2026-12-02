// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Pure-logic rendering helpers (no GL): frustum culling, tone mapping, exposure, fog, LOD.
#pragma once

#include "Core/Math.h"
#include <vector>

namespace strata {

// Culling helpers on top of the core Frustum (Core/Math.h).
bool FrustumIntersectsSphere(const Frustum& f, const Vec3& center, float radius);
// Local-space box under a world matrix (conservative: bounds of the transformed corners).
// Invalid (empty) bounds are never culled.
bool FrustumIntersectsTransformedAABB(const Frustum& f, const AABB& local, const Mat4& world);

enum class ToneMapper { ACES = 0, Reinhard = 1, Filmic = 2, Linear = 3 };
const char* ToneMapperName(ToneMapper t);
// CPU reference of the operators in the post shader (per channel, input already exposed).
float ToneMapChannel(ToneMapper t, float x);

// Exposure multiplier from an exposure-value offset in stops: 2^ev.
float ExposureFromEV(float ev);
float EVFromExposure(float exposure);

enum class FogMode { Exp, Exp2, Linear };
// Fraction of fog (0 = clear, 1 = fully fogged) at `distance`. For Linear, density is 1/endDistance.
float FogFactor(FogMode mode, float density, float distance);
// Exponential height fog: density falls off with altitude (falloff per world unit, 0 = uniform).
float HeightFogFactor(float density, float heightFalloff, float camY, float pointY, float distance);

// LOD pick from projected size. `distance` is camera to object center, `radius` bounding radius,
// `fovY` radians. `thresholds` are descending screen-height fractions (LOD0 above thresholds[0], ...).
// `current` (or -1) applies hysteresis so objects do not flicker at a boundary. Returns -1 = culled
// (smaller than the last threshold when `cullBelowLast`).
int SelectLod(float distance, float radius, float fovY, const std::vector<float>& thresholds,
              int current = -1, float hysteresis = 0.1f, bool cullBelowLast = false);
float ScreenHeightFraction(float distance, float radius, float fovY);

} // namespace strata
