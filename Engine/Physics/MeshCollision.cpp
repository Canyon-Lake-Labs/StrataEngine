// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Physics/MeshCollision.h"
#include "Renderer/Mesh.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <numeric>
#include <unordered_map>

namespace strata::phys {

namespace {
constexpr int kLeafTris = 4;
constexpr int kMaxHullPoints = 48;

AABB TriBox(const std::vector<Vec3>& v, const uint32_t* t) {
    AABB b;
    b.Expand(v[t[0]]); b.Expand(v[t[1]]); b.Expand(v[t[2]]);
    return b;
}
}

void TriMesh::Build(const std::vector<Vec3>& v, const std::vector<uint32_t>& idx) {
    verts = v;
    nodes.clear();
    bounds = AABB();
    size_t n = idx.size() / 3;
    std::vector<uint32_t> order(n);
    std::iota(order.begin(), order.end(), 0u);
    std::vector<Vec3> centers(n);
    std::vector<AABB> boxes(n);
    for (size_t i = 0; i < n; ++i) {
        boxes[i] = TriBox(verts, &idx[i * 3]);
        centers[i] = boxes[i].Center();
        bounds.Expand(boxes[i]);
    }
    nodes.reserve(n / 2 + 1);
    // Recursive median split on the longest axis of the centroid box.
    struct Rec {
        std::vector<Node>& nodes; std::vector<uint32_t>& order;
        const std::vector<AABB>& boxes; const std::vector<Vec3>& centers;
        int Go(int lo, int hi) {
            int id = (int)nodes.size();
            nodes.emplace_back();
            AABB b, cb;
            for (int i = lo; i < hi; ++i) { b.Expand(boxes[order[i]]); cb.Expand(centers[order[i]]); }
            nodes[id].box = b;
            if (hi - lo <= kLeafTris) { nodes[id].first = lo; nodes[id].count = hi - lo; return id; }
            Vec3 e = cb.Size();
            int ax = (e.x >= e.y && e.x >= e.z) ? 0 : (e.y >= e.z ? 1 : 2);
            int mid = (lo + hi) / 2;
            std::nth_element(order.begin() + lo, order.begin() + mid, order.begin() + hi,
                             [&](uint32_t a, uint32_t c) { return centers[a][ax] < centers[c][ax]; });
            int l = Go(lo, mid), r = Go(mid, hi);
            nodes[id].left = l; nodes[id].right = r;
            return id;
        }
    } rec{nodes, order, boxes, centers};
    if (n) rec.Go(0, (int)n);
    tris.resize(idx.size());
    for (size_t i = 0; i < n; ++i)
        for (int k = 0; k < 3; ++k) tris[i * 3 + k] = idx[order[i] * 3 + k];
}

void TriMesh::Query(const AABB& box, std::vector<int>& out) const {
    if (nodes.empty()) return;
    int stack[64], sp = 0;
    stack[sp++] = 0;
    while (sp) {
        const Node& nd = nodes[stack[--sp]];
        if (!nd.box.Intersects(box)) continue;
        if (nd.left < 0) {
            for (int i = 0; i < nd.count; ++i) {
                int t = nd.first + i;
                if (TriBox(verts, &tris[t * 3]).Intersects(box)) out.push_back(t);
            }
        } else if (sp < 62) {
            stack[sp++] = nd.left;
            stack[sp++] = nd.right;
        }
    }
}

bool TriMesh::Raycast(const Vec3& o, const Vec3& d, float maxT, float& t) const {
    if (nodes.empty()) return false;
    Ray ray;
    ray.origin = o; ray.direction = d;
    float best = maxT; bool hit = false;
    int stack[64], sp = 0;
    stack[sp++] = 0;
    while (sp) {
        const Node& nd = nodes[stack[--sp]];
        float tn, tf;
        if (!RayAABB(ray, nd.box, tn, tf) || tn > best) continue;
        if (nd.left < 0) {
            for (int i = 0; i < nd.count; ++i) {
                const uint32_t* tr = &tris[(nd.first + i) * 3];
                float h;
                if (RayTriangle(ray, verts[tr[0]], verts[tr[1]], verts[tr[2]], h) && h >= 0 && h < best) {
                    best = h; hit = true;
                }
            }
        } else if (sp < 62) {
            stack[sp++] = nd.left;
            stack[sp++] = nd.right;
        }
    }
    if (hit) t = best;
    return hit;
}

Hull BuildHull(const std::vector<Vec3>& points) {
    Hull h;
    if (points.size() < 4) return h;
    // Reduce to extreme points along a fixed direction set.
    std::vector<Vec3> dirs;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y)
            for (int z = -1; z <= 1; ++z)
                if (x || y || z) dirs.push_back(Normalize(Vec3((float)x, (float)y, (float)z)));
    dirs.push_back(Normalize(Vec3(1, 2, 0.3f)));  dirs.push_back(Normalize(Vec3(-1, 2, -0.3f)));
    dirs.push_back(Normalize(Vec3(0.3f, -1, 2))); dirs.push_back(Normalize(Vec3(-0.3f, -1, -2)));
    dirs.push_back(Normalize(Vec3(2, 0.3f, 1)));  dirs.push_back(Normalize(Vec3(-2, -0.3f, -1)));
    std::vector<Vec3> pts;
    if (points.size() <= (size_t)kMaxHullPoints) pts = points;
    else
        for (const Vec3& d : dirs) {
            size_t best = 0; float bd = -1e30f;
            for (size_t i = 0; i < points.size(); ++i) {
                float s = Dot(points[i], d);
                if (s > bd) { bd = s; best = i; }
            }
            pts.push_back(points[best]);
        }
    // Drop duplicates.
    std::vector<Vec3> u;
    for (const Vec3& p : pts) {
        bool dup = false;
        for (const Vec3& q : u) if (LengthSq(p - q) < 1e-10f) { dup = true; break; }
        if (!dup) u.push_back(p);
    }
    if (u.size() < 4) return h;
    AABB bb;
    for (auto& p : u) bb.Expand(p);
    float eps = 1e-4f * std::max(1e-3f, Length(bb.Size()));
    // Every point triple whose plane has all other points on one side is a hull face.
    for (size_t i = 0; i < u.size(); ++i)
        for (size_t j = i + 1; j < u.size(); ++j)
            for (size_t k = j + 1; k < u.size(); ++k) {
                Vec3 n = Cross(u[j] - u[i], u[k] - u[i]);
                float l = Length(n);
                if (l < 1e-9f) continue;
                n = n / l;
                float d = Dot(n, u[i]);
                int pos = 0, neg = 0;
                for (size_t m = 0; m < u.size() && (pos == 0 || neg == 0); ++m) {
                    float s = Dot(n, u[m]) - d;
                    if (s > eps) ++pos; else if (s < -eps) ++neg;
                }
                if (pos && neg) continue;
                if (pos) { n = -n; d = -d; }
                bool dup = false;
                for (auto& p : h.planes)
                    if (Dot(p.n, n) > 0.9999f && std::fabs(p.d - d) < eps * 4) { dup = true; break; }
                if (!dup) h.planes.push_back({n, d});
            }
    if (h.planes.size() < 4) { h.planes.clear(); return h; }
    // Keep only points that lie on the hull surface.
    for (const Vec3& p : u) {
        int on = 0;
        for (auto& pl : h.planes) if (std::fabs(Dot(pl.n, p) - pl.d) < eps * 4) ++on;
        if (on >= 3) h.verts.push_back(p);
    }
    if (h.verts.size() < 4) { h.verts.clear(); h.planes.clear(); }
    return h;
}

namespace {
struct Cached {
    size_t nv = 0, ni = 0;
    std::unique_ptr<TriMesh> tri;
    std::unique_ptr<Hull> hull;
};
std::unordered_map<const Mesh*, Cached>& Cache() {
    static std::unordered_map<const Mesh*, Cached> c;
    return c;
}
Cached& Entry(const Mesh* m) {
    Cached& c = Cache()[m];
    if (c.nv != m->Vertices().size() || c.ni != m->Indices().size()) {
        c = Cached{};
        c.nv = m->Vertices().size();
        c.ni = m->Indices().size();
    }
    return c;
}
}

const TriMesh* GetTriMesh(const Mesh* mesh) {
    if (!mesh || mesh->Indices().size() < 3) return nullptr;
    Cached& c = Entry(mesh);
    if (!c.tri) {
        std::vector<Vec3> v;
        v.reserve(mesh->Vertices().size());
        for (auto& x : mesh->Vertices()) v.push_back(x.position);
        c.tri = std::make_unique<TriMesh>();
        c.tri->Build(v, mesh->Indices());
    }
    return c.tri.get();
}

const Hull* GetHull(const Mesh* mesh) {
    if (!mesh || mesh->Vertices().size() < 4) return nullptr;
    Cached& c = Entry(mesh);
    if (!c.hull) {
        std::vector<Vec3> v;
        v.reserve(mesh->Vertices().size());
        for (auto& x : mesh->Vertices()) v.push_back(x.position);
        c.hull = std::make_unique<Hull>(BuildHull(v));
    }
    return c.hull->Valid() ? c.hull.get() : nullptr;
}

} // namespace strata::phys
