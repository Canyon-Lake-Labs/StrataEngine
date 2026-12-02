// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Narrowphase for the Strata physics solver: sphere/sphere, sphere/box, box/box
// (SAT + face clipping, edge-edge fallback) and the floor plane.
#include "Physics/PhysicsInternal.h"
#include <cmath>
#include <vector>
#include <algorithm>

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
    int farIdx = -1; float best = -1;
    for (int i = 0; i < count; ++i) {
        if (used[i]) continue;
        float d = LengthSq(in[i].p - in[sel[0]].p);
        if (d > best) { best = d; farIdx = i; }
    }
    sel[1] = farIdx; used[farIdx] = true;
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

// ---- Mesh colliders ---------------------------------------------------------
bool ExpandConvex(const ShapeW& S, ConvexW& o) {
    o.nv = o.np = 0;
    if (S.sphere || S.tri) return false;
    if (S.hull) {
        const Hull& h = *S.hull;
        for (const Vec3& v : h.verts) {
            if (o.nv >= 48) break;
            o.v[o.nv++] = S.c + S.q * ((v - S.hullCenter) * S.hullScale);
        }
        Vec3 inv(1.0f / std::max(S.hullScale.x, 1e-6f), 1.0f / std::max(S.hullScale.y, 1e-6f),
                 1.0f / std::max(S.hullScale.z, 1e-6f));
        for (const HullPlane& pl : h.planes) {
            if (o.np >= 48) break;
            Vec3 ns = pl.n * inv;
            float len = Length(ns);
            if (len < 1e-9f) continue;
            Vec3 nw = S.q * (ns / len);
            o.p[o.np++] = {nw, Dot(nw, S.c) + (pl.d - Dot(pl.n, S.hullCenter)) / len};
        }
        return o.nv >= 4 && o.np >= 4;
    }
    for (int i = 0; i < 8; ++i)
        o.v[o.nv++] = S.c + S.axis[0] * ((i & 1) ? S.half.x : -S.half.x) +
                      S.axis[1] * ((i & 2) ? S.half.y : -S.half.y) + S.axis[2] * ((i & 4) ? S.half.z : -S.half.z);
    for (int i = 0; i < 3; ++i)
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            Vec3 n = S.axis[i] * (float)sgn;
            o.p[o.np++] = {n, Dot(n, S.c) + S.half[i]};
        }
    return true;
}

namespace {

// Sphere vs convex (box or hull); face-region accurate.
bool SphereConvex(const ShapeW& S, const ShapeW& X, ManifoldW& m) {
    ConvexW cx;
    if (!ExpandConvex(X, cx)) return false;
    float best = -1e30f; int bi = 0;
    for (int i = 0; i < cx.np; ++i) {
        float d = Dot(cx.p[i].n, S.c) - cx.p[i].d;
        if (d > best) { best = d; bi = i; }
    }
    float sep = best - S.r;
    if (sep > kSpeculativeMargin) return false;
    m.n = cx.p[bi].n;
    m.count = 1;
    m.pts[0].sep = sep;
    m.pts[0].p = S.c - m.n * (S.r + sep * 0.5f);
    return true;
}

// Convex vs convex by face-normal SAT; contacts are the incident vertices under the reference face.
bool ConvexConvex(const ShapeW& A, const ShapeW& B, ManifoldW& m) {
    ConvexW ca, cb;
    if (!ExpandConvex(A, ca) || !ExpandConvex(B, cb)) return false;
    float bestSep = -1e30f; int bestI = -1; bool refIsB = true;
    for (int pass = 0; pass < 2; ++pass) {
        const ConvexW& R = pass == 0 ? cb : ca;
        const ConvexW& I = pass == 0 ? ca : cb;
        for (int i = 0; i < R.np; ++i) {
            float mn = 1e30f;
            for (int k = 0; k < I.nv; ++k) mn = std::min(mn, Dot(R.p[i].n, I.v[k]) - R.p[i].d);
            if (mn > kSpeculativeMargin) return false;
            if (mn > bestSep + (pass == 0 ? 0.0f : kFacePreference)) { bestSep = mn; bestI = i; refIsB = pass == 0; }
        }
    }
    const ConvexW& R = refIsB ? cb : ca;
    const ConvexW& I = refIsB ? ca : cb;
    Vec3 n = R.p[bestI].n;
    ContactPoint pts[16];
    int np = 0;
    // Deepest incident vertices first so the 16-point cap keeps the important ones.
    for (int k = 0; k < I.nv; ++k) {
        float s = Dot(n, I.v[k]) - R.p[bestI].d;
        if (s > kSpeculativeMargin) continue;
        ContactPoint c; c.sep = s; c.p = I.v[k] - n * (s * 0.5f);
        if (np < 16) pts[np++] = c;
        else {
            int w = 0;
            for (int j = 1; j < 16; ++j) if (pts[j].sep > pts[w].sep) w = j;
            if (s < pts[w].sep) pts[w] = c;
        }
    }
    if (np == 0) return false;
    Reduce(pts, np, refIsB ? n : -n, m);
    return true;
}

Vec3 ClosestOnTriangle(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c) {
    Vec3 ab = b - a, ac = c - a, ap = p - a;
    float d1 = Dot(ab, ap), d2 = Dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return a;
    Vec3 bp = p - b;
    float d3 = Dot(ab, bp), d4 = Dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return b;
    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + ab * (d1 / (d1 - d3));
    Vec3 cp = p - c;
    float d5 = Dot(ab, cp), d6 = Dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return c;
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + ac * (d2 / (d2 - d6));
    float va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0)
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    float denom = 1.0f / (va + vb + vc);
    return a + ab * (vb * denom) + ac * (vc * denom);
}

bool InsideTriangle(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& n, float tol) {
    Vec3 e[3] = {b - a, c - b, a - c};
    Vec3 v[3] = {a, b, c};
    for (int i = 0; i < 3; ++i) {
        Vec3 out = Cross(e[i], n);                  // points away from the triangle interior
        float len = Length(out);
        if (len < 1e-9f) return false;
        if (Dot(out, p - v[i]) / len > tol) return false;
    }
    return true;
}

// Static triangle mesh T vs sphere/box/hull X. Normal points from T toward X.
bool TriVs(const ShapeW& T, const ShapeW& X, ManifoldW& m) {
    if (X.tri) return false;
    Vec3 ext = X.sphere ? Vec3(X.r, X.r, X.r)
                        : Abs(X.axis[0]) * X.half.x + Abs(X.axis[1]) * X.half.y + Abs(X.axis[2]) * X.half.z;
    Vec3 pad(kSpeculativeMargin + 0.001f);
    AABB wb(X.c - ext - pad, X.c + ext + pad);
    Mat4 inv = T.W.Inverse();
    std::vector<int> hits;
    T.tri->Query(wb.Transformed(inv), hits);
    if (hits.empty()) return false;
    ConvexW cx;
    bool convex = !X.sphere && ExpandConvex(X, cx);
    if (!X.sphere && !convex) return false;

    struct Cand { ContactPoint c; Vec3 n; };
    std::vector<Cand> cands;
    for (int ti : hits) {
        const uint32_t* t = &T.tri->tris[ti * 3];
        Vec3 a = T.W.TransformPoint(T.tri->verts[t[0]]);
        Vec3 b = T.W.TransformPoint(T.tri->verts[t[1]]);
        Vec3 c = T.W.TransformPoint(T.tri->verts[t[2]]);
        Vec3 nrm = Cross(b - a, c - a);
        float nl = Length(nrm);
        if (nl < 1e-10f) continue;
        nrm = nrm / nl;
        if (Dot(nrm, X.c - a) < 0) nrm = -nrm;
        if (X.sphere) {
            Vec3 cp = ClosestOnTriangle(X.c, a, b, c);
            Vec3 d = X.c - cp;
            float dist = Length(d);
            if (dist > X.r + kSpeculativeMargin) continue;
            Vec3 n = dist > 1e-6f ? d / dist : nrm;
            float sep = dist - X.r;
            cands.push_back({{cp + n * (sep * 0.5f), sep}, n});
            continue;
        }
        float mn = 1e30f;
        for (int k = 0; k < cx.nv; ++k) mn = std::min(mn, Dot(nrm, cx.v[k] - a));
        if (mn > kSpeculativeMargin) continue;
        bool separated = false;
        Vec3 tv[3] = {a, b, c};
        for (int i = 0; i < cx.np && !separated; ++i) {
            float tm = 1e30f;
            for (int k = 0; k < 3; ++k) tm = std::min(tm, Dot(cx.p[i].n, tv[k]) - cx.p[i].d);
            separated = tm > kSpeculativeMargin;
        }
        if (separated) continue;
        for (int k = 0; k < cx.nv; ++k) {
            float s = Dot(nrm, cx.v[k] - a);
            if (s > kSpeculativeMargin) continue;
            Vec3 proj = cx.v[k] - nrm * s;
            if (!InsideTriangle(proj, a, b, c, nrm, 0.01f)) continue;
            cands.push_back({{cx.v[k] - nrm * (s * 0.5f), s}, nrm});
        }
        for (int k = 0; k < 3; ++k) {   // triangle corners poking into the convex body
            float worst = -1e30f;
            for (int i = 0; i < cx.np; ++i) worst = std::max(worst, Dot(cx.p[i].n, tv[k]) - cx.p[i].d);
            if (worst <= 0) cands.push_back({{tv[k], worst}, nrm});
        }
        if (cands.size() > 512) break;
    }
    if (cands.empty()) return false;
    size_t bi = 0;
    for (size_t i = 1; i < cands.size(); ++i) if (cands[i].c.sep < cands[bi].c.sep) bi = i;
    Vec3 n0 = cands[bi].n;
    ContactPoint pts[16];
    int np = 0;
    for (auto& cd : cands) {
        if (Dot(cd.n, n0) < 0.85f) continue;
        if (np < 16) pts[np++] = cd.c;
        else {
            int w = 0;
            for (int j = 1; j < 16; ++j) if (pts[j].sep > pts[w].sep) w = j;
            if (cd.c.sep < pts[w].sep) pts[w] = cd.c;
        }
    }
    Reduce(pts, np, n0, m);
    return m.count > 0;
}

} // namespace

bool Collide(const ShapeW& A, const ShapeW& B, ManifoldW& m) {
    m.count = 0;
    if (A.tri || B.tri) {
        if (A.tri && B.tri) return false;
        if (B.tri) return TriVs(B, A, m);
        if (!TriVs(A, B, m)) return false;
        m.n = -m.n;
        return true;
    }
    if (A.hull || B.hull) {
        if (A.sphere) return SphereConvex(A, B, m);
        if (B.sphere) {
            if (!SphereConvex(B, A, m)) return false;
            m.n = -m.n;
            return true;
        }
        return ConvexConvex(A, B, m);
    }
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
    if (S.tri) {
        Mat4 inv = S.W.Inverse();
        Vec3 lo = inv.TransformPoint(o), ld = inv.TransformDir(dir);
        float ll = Length(ld);
        if (ll < 1e-12f) return false;
        float lt = 0;
        if (!S.tri->Raycast(lo, ld / ll, maxDist * ll * 2.0f, lt)) return false;
        t = Length(S.W.TransformPoint(lo + (ld / ll) * lt) - o);
        return t <= maxDist;
    }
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
