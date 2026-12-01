// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Narrowphase for the Strata physics solver: sphere/sphere, sphere/box, box/box
// (SAT + face clipping, edge-edge fallback) and the floor plane.
#include "Physics/PhysicsInternal.h"
#include <cmath>

namespace strata::phys {

namespace {

constexpr float kEdgePreference = 0.005f;   // an edge axis must beat the best face axis by this much
constexpr float kFacePreference = 0.0005f;  // prefer A's face over B's on near ties

// Picks up to 4 well-spread points (deepest first, then farthest, then the two
// that maximize the polygon area on either side).
void Reduce(const ContactPoint* in, int count, const Vec3& n, ManifoldW& m) {
    m.n = n;
    if (count <= kMaxManifoldPoints) {
        for (int i = 0; i < count; ++i) m.pts[i] = in[i];
        m.count = count;
        return;
    }
    bool used[16] = {};
    int sel[4];
    int deepest = 0;
    for (int i = 1; i < count; ++i) if (in[i].sep < in[deepest].sep) deepest = i;
    sel[0] = deepest; used[deepest] = true;
    int far = -1; float best = -1;
    for (int i = 0; i < count; ++i) {
        if (used[i]) continue;
        float d = LengthSq(in[i].p - in[sel[0]].p);
        if (d > best) { best = d; far = i; }
    }
    sel[1] = far; used[far] = true;
    Vec3 e = in[sel[1]].p - in[sel[0]].p;
    int pos = -1, neg = -1; float bp = 0, bn = 0;
    for (int i = 0; i < count; ++i) {
        if (used[i]) continue;
        float a = Dot(Cross(e, in[i].p - in[sel[0]].p), n);
        if (a > bp) { bp = a; pos = i; }
        if (a < bn) { bn = a; neg = i; }
    }
    int k = 2;
    if (pos >= 0) { sel[k++] = pos; used[pos] = true; }
    if (neg >= 0) { sel[k++] = neg; used[neg] = true; }
    for (int i = 0; i < count && k < 4; ++i) if (!used[i]) { sel[k++] = i; used[i] = true; }
    for (int i = 0; i < k; ++i) m.pts[i] = in[sel[i]];
    m.count = k;
}

bool SphereSphere(const ShapeW& A, const ShapeW& B, ManifoldW& m) {
    Vec3 d = A.c - B.c;
    float dist = Length(d);
    float sep = dist - A.r - B.r;
    if (sep > kSpeculativeMargin) return false;
    Vec3 n = dist > 1e-6f ? d / dist : Vec3(0, 1, 0);
    m.n = n;
    m.count = 1;
    m.pts[0].sep = sep;
    m.pts[0].p = ((A.c - n * A.r) + (B.c + n * B.r)) * 0.5f;
    return true;
}

// Sphere S vs box X; normal in `m` points from the box toward the sphere.
bool SphereBox(const ShapeW& S, const ShapeW& X, ManifoldW& m) {
    Vec3 rel = S.c - X.c;
    Vec3 local(Dot(rel, X.axis[0]), Dot(rel, X.axis[1]), Dot(rel, X.axis[2]));
    Vec3 cl(Clamp(local.x, -X.half.x, X.half.x), Clamp(local.y, -X.half.y, X.half.y),
            Clamp(local.z, -X.half.z, X.half.z));
    Vec3 diff = local - cl;
    float dist = Length(diff);
    Vec3 n, onBox;
    float sep;
    if (dist > 1e-6f) {
        sep = dist - S.r;
        if (sep > kSpeculativeMargin) return false;
        Vec3 nl = diff / dist;
        n = X.axis[0] * nl.x + X.axis[1] * nl.y + X.axis[2] * nl.z;
        onBox = X.c + X.axis[0] * cl.x + X.axis[1] * cl.y + X.axis[2] * cl.z;
    } else {   // center inside the box: leave through the nearest face
        float pen[3];
        int k = 0;
        for (int i = 0; i < 3; ++i) pen[i] = X.half[i] - std::fabs(local[i]);
        for (int i = 1; i < 3; ++i) if (pen[i] < pen[k]) k = i;
        float s = local[k] >= 0 ? 1.0f : -1.0f;
        n = X.axis[k] * s;
        sep = -(pen[k] + S.r);
        onBox = S.c + n * pen[k];
    }
    m.n = n;
    m.count = 1;
    m.pts[0].sep = sep;
    m.pts[0].p = (onBox + (S.c - n * S.r)) * 0.5f;
    return true;
}

// Sutherland-Hodgman clip of a polygon against dot(p - c, axis) <= limit.
int ClipPoly(const Vec3* in, int n, const Vec3& c, const Vec3& axis, float limit, Vec3* out) {
    int cnt = 0;
    for (int i = 0; i < n; ++i) {
        Vec3 a = in[i], b = in[(i + 1) % n];
        float da = Dot(a - c, axis) - limit, db = Dot(b - c, axis) - limit;
        if (da <= 0) out[cnt++] = a;
        if ((da < 0 && db > 0) || (da > 0 && db < 0)) {
            float t = da / (da - db);
            out[cnt++] = a + (b - a) * t;
        }
        if (cnt > 10) break;
    }
    return cnt;
}

bool BoxBox(const ShapeW& A, const ShapeW& B, ManifoldW& m) {
    Vec3 d = A.c - B.c;
    auto sepOn = [&](const Vec3& L) {
        float ra = 0, rb = 0;
        for (int i = 0; i < 3; ++i) {
            ra += A.half[i] * std::fabs(Dot(A.axis[i], L));
            rb += B.half[i] * std::fabs(Dot(B.axis[i], L));
        }
        return std::fabs(Dot(d, L)) - ra - rb;
    };
    int bestA = 0, bestB = 0;
    float sA = -1e30f, sB = -1e30f;
    for (int i = 0; i < 3; ++i) {
        float s = sepOn(A.axis[i]);
        if (s > kSpeculativeMargin) return false;
        if (s > sA) { sA = s; bestA = i; }
        s = sepOn(B.axis[i]);
        if (s > kSpeculativeMargin) return false;
        if (s > sB) { sB = s; bestB = i; }
    }
    int ei = -1, ej = -1;
    float sE = -1e30f;
    Vec3 eAxis;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            Vec3 L = Cross(A.axis[i], B.axis[j]);
            float len = Length(L);
            if (len < 1e-4f) continue;
            L = L / len;
            float s = sepOn(L);
            if (s > kSpeculativeMargin) return false;
            if (s > sE) { sE = s; ei = i; ej = j; eAxis = L; }
        }

    bool refIsB = sB > sA + kFacePreference;
    float sFace = refIsB ? sB : sA;
    if (ei >= 0 && sE > sFace + kEdgePreference) {
        Vec3 n = eAxis;
        if (Dot(n, d) < 0) n = -n;   // B -> A
        Vec3 pA = A.c, pB = B.c;
        for (int k = 0; k < 3; ++k) {
            if (k != ei) pA += A.axis[k] * ((Dot(A.axis[k], n) > 0 ? -1.0f : 1.0f) * A.half[k]);
            if (k != ej) pB += B.axis[k] * ((Dot(B.axis[k], n) > 0 ? 1.0f : -1.0f) * B.half[k]);
        }
        Vec3 dA = A.axis[ei], dB = B.axis[ej], r = pA - pB;
        float b = Dot(dA, dB), e = Dot(dA, r), f = Dot(dB, r);
        float den = 1.0f - b * b;
        float s = den > 1e-6f ? (b * f - e) / den : 0.0f;
        float t = den > 1e-6f ? (f - b * e) / den : 0.0f;
        s = Clamp(s, -A.half[ei], A.half[ei]);
        t = Clamp(t, -B.half[ej], B.half[ej]);
        Vec3 qa = pA + dA * s, qb = pB + dB * t;
        m.n = n;
        m.count = 1;
        m.pts[0].p = (qa + qb) * 0.5f;
        m.pts[0].sep = sE;
        return true;
    }

    const ShapeW& R = refIsB ? B : A;
    const ShapeW& I = refIsB ? A : B;
    int ri = refIsB ? bestB : bestA;
    // Outward normal of the reference face that looks at the incident box.
    Vec3 rToI = I.c - R.c;
    Vec3 nR = R.axis[ri] * (Dot(R.axis[ri], rToI) >= 0 ? 1.0f : -1.0f);

    int mi = 0; float bestDot = -1;
    for (int k = 0; k < 3; ++k) {
        float a = std::fabs(Dot(I.axis[k], nR));
        if (a > bestDot) { bestDot = a; mi = k; }
    }
    Vec3 ni = I.axis[mi] * (Dot(I.axis[mi], nR) > 0 ? -1.0f : 1.0f);
    int u = (mi + 1) % 3, v = (mi + 2) % 3;
    Vec3 fc = I.c + ni * I.half[mi];
    Vec3 eu = I.axis[u] * I.half[u], ev = I.axis[v] * I.half[v];
    Vec3 poly[16] = {fc + eu + ev, fc - eu + ev, fc - eu - ev, fc + eu - ev};
    Vec3 tmp[16];
    int cnt = 4;
    int j1 = (ri + 1) % 3, j2 = (ri + 2) % 3;
    const int side[4] = {j1, j1, j2, j2};
    const float sgn[4] = {1, -1, 1, -1};
    for (int s = 0; s < 4 && cnt > 0; ++s) {
        cnt = ClipPoly(poly, cnt, R.c, R.axis[side[s]] * sgn[s], R.half[side[s]], tmp);
        for (int i = 0; i < cnt; ++i) poly[i] = tmp[i];
    }
    Vec3 faceC = R.c + nR * R.half[ri];
    ContactPoint pts[16];
    int np = 0;
    for (int i = 0; i < cnt; ++i) {
        float s = Dot(poly[i] - faceC, nR);
        if (s > kSpeculativeMargin) continue;
        pts[np].sep = s;
        pts[np].p = poly[i] - nR * (s * 0.5f);
        ++np;
    }
    if (np == 0) return false;
    Reduce(pts, np, refIsB ? nR : -nR, m);
    return true;
}

} // namespace

bool Collide(const ShapeW& A, const ShapeW& B, ManifoldW& m) {
    m.count = 0;
    if (A.sphere && B.sphere) return SphereSphere(A, B, m);
    if (A.sphere) return SphereBox(A, B, m);
    if (B.sphere) {
        if (!SphereBox(B, A, m)) return false;
        m.n = -m.n;
        return true;
    }
    return BoxBox(A, B, m);
}

bool CollidePlane(const ShapeW& S, float planeY, ManifoldW& m) {
    m.count = 0;
    m.n = Vec3(0, 1, 0);
    if (S.sphere) {
        float sep = S.c.y - S.r - planeY;
        if (sep > kSpeculativeMargin) return false;
        m.count = 1;
        m.pts[0].sep = sep;
        m.pts[0].p = Vec3(S.c.x, planeY + sep * 0.5f, S.c.z);
        return true;
    }
    ContactPoint pts[8];
    int np = 0;
    for (int i = 0; i < 8; ++i) {
        Vec3 corner = S.c + S.axis[0] * ((i & 1) ? S.half.x : -S.half.x) +
                      S.axis[1] * ((i & 2) ? S.half.y : -S.half.y) +
                      S.axis[2] * ((i & 4) ? S.half.z : -S.half.z);
        float sep = corner.y - planeY;
        if (sep > kSpeculativeMargin) continue;
        pts[np].sep = sep;
        pts[np].p = Vec3(corner.x, corner.y - sep * 0.5f, corner.z);
        ++np;
    }
    if (np == 0) return false;
    Reduce(pts, np, m.n, m);
    return true;
}

bool RaycastShape(const ShapeW& S, const Vec3& o, const Vec3& dir, float maxDist, float& t) {
    if (S.sphere) {
        Vec3 oc = o - S.c;
        float b = Dot(oc, dir), c = Dot(oc, oc) - S.r * S.r;
        float disc = b * b - c;
        if (disc < 0) return false;
        float sq = std::sqrt(disc);
        t = -b - sq;
        if (t < 0) t = (c <= 0) ? 0.0f : -b + sq;
        return t >= 0 && t <= maxDist;
    }
    Vec3 rel = o - S.c;
    float tmin = 0, tmax = maxDist;
    for (int i = 0; i < 3; ++i) {
        float po = Dot(rel, S.axis[i]), pd = Dot(dir, S.axis[i]);
        if (std::fabs(pd) < 1e-8f) {
            if (std::fabs(po) > S.half[i]) return false;
            continue;
        }
        float t1 = (-S.half[i] - po) / pd, t2 = (S.half[i] - po) / pd;
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return false;
    }
    t = tmin;
    return true;
}

} // namespace strata::phys
