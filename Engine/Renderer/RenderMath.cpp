// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Renderer/RenderMath.h"
#include <algorithm>
#include <cmath>

namespace strata {

bool FrustumIntersectsSphere(const Frustum& f, const Vec3& p, float r) {
    for (const auto& pl : f.planes)
        if (pl.Distance(p) < -r) return false;
    return true;
}

bool FrustumIntersectsTransformedAABB(const Frustum& f, const AABB& local, const Mat4& world) {
    if (!local.Valid()) return true;
    AABB w;
    for (int i = 0; i < 8; ++i)
        w.Expand(world.TransformPoint({(i & 1) ? local.max.x : local.min.x, (i & 2) ? local.max.y : local.min.y,
                                       (i & 4) ? local.max.z : local.min.z}));
    return f.Intersects(w);
}

const char* ToneMapperName(ToneMapper t) {
    switch (t) {
    case ToneMapper::ACES: return "ACES";
    case ToneMapper::Reinhard: return "Reinhard";
    case ToneMapper::Filmic: return "Filmic";
    case ToneMapper::Linear: return "Linear (clamp)";
    }
    return "ACES";
}

float ToneMapChannel(ToneMapper t, float x) {
    x = std::max(x, 0.0f);
    auto sat = [](float v) { return std::min(std::max(v, 0.0f), 1.0f); };
    switch (t) {
    case ToneMapper::Reinhard: return x / (1.0f + x);
    case ToneMapper::Filmic: {   // Hable/Uncharted 2 curve, normalised by white point 11.2
        auto f = [](float v) { return ((v * (0.15f * v + 0.05f) + 0.004f) / (v * (0.15f * v + 0.5f) + 0.06f)) - 0.02f / 0.3f; };
        return sat(f(x * 2.0f) / f(11.2f));
    }
    case ToneMapper::Linear: return sat(x);
    case ToneMapper::ACES:
    default: return sat((x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f));
    }
}

float ExposureFromEV(float ev) { return std::exp2(ev); }
float EVFromExposure(float e) { return std::log2(std::max(e, 1e-6f)); }

float FogFactor(FogMode mode, float density, float d) {
    density = std::max(density, 0.0f); d = std::max(d, 0.0f);
    float f = 0.0f;
    switch (mode) {
    case FogMode::Exp: f = 1.0f - std::exp(-density * d); break;
    case FogMode::Exp2: f = 1.0f - std::exp(-(density * d) * (density * d)); break;
    case FogMode::Linear: f = density * d; break;
    }
    return std::min(std::max(f, 0.0f), 1.0f);
}

float HeightFogFactor(float density, float falloff, float camY, float pointY, float d) {
    density = std::max(density, 0.0f); falloff = std::max(falloff, 0.0f); d = std::max(d, 0.0f);
    float dy = pointY - camY;
    float k = falloff * dy;
    // Integral of density*exp(-falloff*y) along the ray; stable limit when the ray is level.
    float avg = std::fabs(k) < 1e-4f ? 1.0f : (1.0f - std::exp(-k)) / k;
    float opticalDepth = density * std::exp(-falloff * camY) * avg * d;
    return std::min(std::max(1.0f - std::exp(-opticalDepth), 0.0f), 1.0f);
}

float ScreenHeightFraction(float distance, float radius, float fovY) {
    float h = 2.0f * std::max(distance, 1e-4f) * std::tan(std::max(fovY, 1e-3f) * 0.5f);
    return std::max(radius, 0.0f) * 2.0f / h;
}

int SelectLod(float distance, float radius, float fovY, const std::vector<float>& th, int current,
              float hysteresis, bool cullBelowLast) {
    if (th.empty()) return 0;
    float s = ScreenHeightFraction(distance, radius, fovY);
    int n = (int)th.size();
    auto pick = [&](float v) { for (int i = 0; i < n; ++i) if (v >= th[i]) return i; return n; };   // n = past last
    int lod = pick(s);
    if (current >= 0 && current <= n && lod != current) {
        // Stay on the current level until the size moves past the threshold by `hysteresis` (relative).
        int hi = pick(s * (1.0f + hysteresis)), lo = pick(s * (1.0f - hysteresis));
        if (current >= hi && current <= lo) lod = current;
    }
    if (lod >= n) return cullBelowLast ? -1 : n - 1;
    return lod;
}

} // namespace strata
