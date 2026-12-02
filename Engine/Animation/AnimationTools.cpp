// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Animation/AnimationTools.h"
#include "Components/Component.h"
#include "Core/FileSystem.h"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace strata {

namespace {
float Lerpf(float a, float b, float t) { return a + (b - a) * t; }
Vec3 LerpV(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
}

BoneTrack* AnimClip::FindTrack(const std::string& b) {
    for (auto& t : tracks) if (t.bone == b) return &t;
    return nullptr;
}
const BoneTrack* AnimClip::FindTrack(const std::string& b) const {
    for (auto& t : tracks) if (t.bone == b) return &t;
    return nullptr;
}
void AnimClip::SortKeys() {
    for (auto& t : tracks)
        std::stable_sort(t.keys.begin(), t.keys.end(), [](const Keyframe& a, const Keyframe& b) { return a.time < b.time; });
    std::stable_sort(events.begin(), events.end(), [](const AnimEvent& a, const AnimEvent& b) { return a.time < b.time; });
}
void AnimClip::RecomputeLength() {
    float l = 0.01f;
    for (auto& t : tracks) if (!t.keys.empty()) l = std::max(l, t.keys.back().time);
    for (auto& e : events) l = std::max(l, e.time);
    length = l;
}

BonePose SampleTrack(const BoneTrack& t, float time) {
    BonePose p;
    if (t.keys.empty()) return p;
    auto toPose = [](const Keyframe& k) { return BonePose{k.position, Quat::FromEuler(k.euler), k.scale}; };
    if (time <= t.keys.front().time) return toPose(t.keys.front());
    if (time >= t.keys.back().time) return toPose(t.keys.back());
    size_t i = 0;
    while (i + 1 < t.keys.size() && t.keys[i + 1].time <= time) ++i;
    const Keyframe& a = t.keys[i];
    const Keyframe& b = t.keys[i + 1];
    float span = b.time - a.time;
    float u = span > 1e-6f ? (time - a.time) / span : 0.0f;
    if (a.interp == Interp::Step) return toPose(a);
    if (a.interp == Interp::Smooth) u = u * u * (3.0f - 2.0f * u);
    p.position = LerpV(a.position, b.position, u);
    p.rotation = Slerp(Quat::FromEuler(a.euler), Quat::FromEuler(b.euler), u);
    p.scale = LerpV(a.scale, b.scale, u);
    return p;
}

Pose SampleClip(const AnimClip& c, float time) {
    time = std::max(0.0f, std::min(time, c.length));
    Pose p;
    for (auto& t : c.tracks) if (!t.keys.empty()) p[t.bone] = SampleTrack(t, time);
    return p;
}

float WrapTime(const AnimClip& c, float t) {
    if (c.length <= 1e-6f) return 0;
    if (c.loop) { t = std::fmod(t, c.length); if (t < 0) t += c.length; return t; }
    return std::max(0.0f, std::min(t, c.length));
}

Pose BlendPoses(const Pose& a, const Pose& b, float w) {
    w = std::max(0.0f, std::min(1.0f, w));
    Pose r = a;
    for (auto& [name, pb] : b) {
        auto it = a.find(name);
        if (it == a.end()) { r[name] = pb; continue; }
        const BonePose& pa = it->second;
        r[name] = {LerpV(pa.position, pb.position, w), Slerp(pa.rotation, pb.rotation, w), LerpV(pa.scale, pb.scale, w)};
    }
    return r;
}

std::vector<AnimEvent> CollectEvents(const AnimClip& c, float t0, float t1) {
    std::vector<AnimEvent> out;
    if (t1 >= t0) {
        for (auto& e : c.events) if (e.time > t0 && e.time <= t1) out.push_back(e);
    } else if (c.loop) {
        for (auto& e : c.events) if (e.time > t0 && e.time <= c.length) out.push_back(e);
        for (auto& e : c.events) if (e.time >= 0 && e.time <= t1) out.push_back(e);
    }
    return out;
}

static Vec3 RootPos(const AnimClip& c, float t) {
    const BoneTrack* tr = c.FindTrack(c.rootBone);
    return tr ? SampleTrack(*tr, t).position : Vec3();
}
Vec3 RootMotionDelta(const AnimClip& c, float t0, float t1) {
    if (c.rootBone.empty() || !c.FindTrack(c.rootBone)) return Vec3();
    if (t1 >= t0) return RootPos(c, t1) - RootPos(c, t0);
    if (!c.loop) return Vec3();
    return (RootPos(c, c.length) - RootPos(c, t0)) + (RootPos(c, t1) - RootPos(c, 0));
}
void StripRootMotion(Pose& p, const std::string& rootBone) {
    auto it = p.find(rootBone);
    if (it != p.end()) { it->second.position.x = 0; it->second.position.z = 0; }
}

std::vector<std::pair<int, float>> BlendSpaceWeights(const BlendSpace& bs, float x, float y) {
    std::vector<std::pair<int, float>> r;
    const int n = (int)bs.samples.size();
    if (n == 0) return r;
    if (n == 1) return {{0, 1.0f}};
    if (!bs.is2D) {
        std::vector<int> idx(n);
        for (int i = 0; i < n; ++i) idx[i] = i;
        std::sort(idx.begin(), idx.end(), [&](int a, int b) { return bs.samples[a].x < bs.samples[b].x; });
        if (x <= bs.samples[idx.front()].x) return {{idx.front(), 1.0f}};
        if (x >= bs.samples[idx.back()].x) return {{idx.back(), 1.0f}};
        for (int k = 0; k + 1 < n; ++k) {
            float xa = bs.samples[idx[k]].x, xb = bs.samples[idx[k + 1]].x;
            if (x >= xa && x <= xb) {
                float u = xb - xa > 1e-6f ? (x - xa) / (xb - xa) : 0.0f;
                return {{idx[k], 1.0f - u}, {idx[k + 1], u}};
            }
        }
        return {{idx.back(), 1.0f}};
    }
    // 2D: inverse-distance weighting over the (up to) three nearest samples.
    std::vector<std::pair<float, int>> d;
    for (int i = 0; i < n; ++i) {
        float dx = bs.samples[i].x - x, dy = bs.samples[i].y - y;
        d.push_back({std::sqrt(dx * dx + dy * dy), i});
    }
    std::sort(d.begin(), d.end());
    if (d[0].first < 1e-5f) return {{d[0].second, 1.0f}};
    int cnt = std::min(3, n);
    float sum = 0;
    for (int k = 0; k < cnt; ++k) sum += 1.0f / d[k].first;
    for (int k = 0; k < cnt; ++k) r.push_back({d[k].second, (1.0f / d[k].first) / sum});
    return r;
}

// ---------------------------------------------------------------- library / state machine
const AnimState* AnimStateMachine::FindState(const std::string& n) const {
    for (auto& s : states) if (s.name == n) return &s;
    return nullptr;
}
const AnimClip* AnimLibrary::FindClip(const std::string& n) const {
    for (auto& c : clips) if (c.name == n) return &c;
    return nullptr;
}
const BlendSpace* AnimLibrary::FindBlendSpace(const std::string& n) const {
    for (auto& b : blendSpaces) if (b.name == n) return &b;
    return nullptr;
}

bool EvaluateCondition(const Condition& c, const std::map<std::string, float>& params) {
    auto it = params.find(c.param);
    float v = it == params.end() ? 0.0f : it->second;
    switch (c.op) {
        case CondOp::Greater: return v > c.value;
        case CondOp::Less: return v < c.value;
        case CondOp::Equal: return std::fabs(v - c.value) < 1e-5f;
        case CondOp::NotEqual: return std::fabs(v - c.value) >= 1e-5f;
        case CondOp::True: return v != 0.0f;
        case CondOp::False: return v == 0.0f;
    }
    return false;
}

AnimMachineRuntime::AnimMachineRuntime(const AnimLibrary* l, const AnimStateMachine* mm) : lib(l), m(mm) {
    params = m->params;
    Enter(m->entry.empty() && !m->states.empty() ? m->states[0].name : m->entry, 0);
}

void AnimMachineRuntime::Enter(const std::string& state, float fadeSeconds) {
    previous = current; prevTime = time;
    current = state; time = 0;
    fadeDuration = fadeSeconds;
    fade = fadeSeconds <= 1e-6f ? 1.0f : 0.0f;
}

float AnimMachineRuntime::StateLength(const std::string& state) const {
    const AnimState* s = m->FindState(state);
    if (!s) return 0;
    if (s->isBlendSpace) {
        const BlendSpace* bs = lib->FindBlendSpace(s->clip);
        if (bs && !bs->samples.empty()) { const AnimClip* c = lib->FindClip(bs->samples[0].clip); return c ? c->length : 0; }
        return 0;
    }
    const AnimClip* c = lib->FindClip(s->clip);
    return c ? c->length : 0;
}

Pose AnimMachineRuntime::StatePose(const std::string& state, float t) const {
    const AnimState* s = m->FindState(state);
    if (!s) return {};
    if (!s->isBlendSpace) {
        const AnimClip* c = lib->FindClip(s->clip);
        return c ? SampleClip(*c, WrapTime(*c, t)) : Pose();
    }
    const BlendSpace* bs = lib->FindBlendSpace(s->clip);
    if (!bs) return {};
    auto px = params.find(bs->paramX), py = params.find(bs->paramY);
    auto w = BlendSpaceWeights(*bs, px == params.end() ? 0.0f : px->second, py == params.end() ? 0.0f : py->second);
    float refLen = StateLength(state);
    float phase = refLen > 1e-6f ? std::fmod(t, refLen) / refLen : 0.0f;
    if (phase < 0) phase += 1.0f;
    Pose out; float acc = 0; bool first = true;
    for (auto& [i, wt] : w) {
        const AnimClip* c = lib->FindClip(bs->samples[i].clip);
        if (!c || wt <= 0) continue;
        Pose p = SampleClip(*c, phase * c->length);
        if (first) { out = p; first = false; acc = wt; }
        else { acc += wt; out = BlendPoses(out, p, wt / acc); }
    }
    return out;
}

void AnimMachineRuntime::Update(float dt) {
    firedEvents.clear(); rootDelta = Vec3();
    const AnimState* s = m->FindState(current);
    if (!s) return;
    float t0 = time, t1 = time + dt * s->speed;
    if (!s->isBlendSpace) {
        if (const AnimClip* c = lib->FindClip(s->clip)) {
            float w0 = WrapTime(*c, t0), w1 = WrapTime(*c, t1);
            auto ev = CollectEvents(*c, w0, w1);
            firedEvents.insert(firedEvents.end(), ev.begin(), ev.end());
            rootDelta = RootMotionDelta(*c, w0, w1);
            t1 = w1;
        }
    } else {
        float len = StateLength(current);
        if (len > 1e-6f) t1 = std::fmod(t1, len);
    }
    time = t1;
    if (fade < 1.0f) {
        prevTime += dt;
        fade = fadeDuration > 1e-6f ? std::min(1.0f, fade + dt / fadeDuration) : 1.0f;
    }
    float len = StateLength(current);
    for (auto& tr : m->transitions) {
        if ((tr.from != current && tr.from != "*") || tr.to == current) continue;
        if (!m->FindState(tr.to)) continue;
        if (tr.hasExitTime && !(len > 1e-6f && time / len >= tr.exitTime)) continue;
        bool ok = true;
        for (auto& c : tr.conditions) if (!EvaluateCondition(c, params)) { ok = false; break; }
        if (!ok) continue;
        Enter(tr.to, tr.duration);
        break;
    }
}

Pose AnimMachineRuntime::CurrentPose() const {
    Pose cur = StatePose(current, time);
    if (fade >= 1.0f || previous.empty()) return cur;
    float u = fade * fade * (3.0f - 2.0f * fade);
    return BlendPoses(StatePose(previous, prevTime), cur, u);
}

// ---------------------------------------------------------------- IK
void SolveTwoBoneIK(const Vec3& root, const Vec3& mid, const Vec3& end, const Vec3& target, const Vec3& pole,
                    Vec3& newMid, Vec3& newEnd) {
    float l1 = Length(mid - root), l2 = Length(end - mid);
    Vec3 to = target - root;
    float dist = Length(to);
    Vec3 dir = dist > 1e-6f ? to / dist : Normalize(end - root);
    float lo = std::fabs(l1 - l2) + 1e-4f, hi = l1 + l2 - 1e-4f;
    float d = std::max(lo, std::min(hi, dist));
    if (hi < lo) d = l1 + l2;
    Vec3 pv = pole - root;
    Vec3 perp = pv - dir * Dot(pv, dir);
    if (Length(perp) < 1e-5f) { Vec3 cm = mid - root; perp = cm - dir * Dot(cm, dir); }
    if (Length(perp) < 1e-5f) perp = Cross(dir, std::fabs(dir.y) < 0.9f ? Vec3(0, 1, 0) : Vec3(1, 0, 0));
    perp = Normalize(perp);
    float a = d > 1e-6f ? (l1 * l1 - l2 * l2 + d * d) / (2 * d) : 0.0f;
    float h = std::sqrt(std::max(0.0f, l1 * l1 - a * a));
    newMid = root + dir * a + perp * h;
    newEnd = root + dir * d;
}

int Skeleton::Find(const std::string& n) const {
    for (size_t i = 0; i < bones.size(); ++i) if (bones[i].name == n) return (int)i;
    return -1;
}
Pose Skeleton::BindPose() const {
    Pose p;
    for (auto& b : bones) p[b.name] = b.bind;
    return p;
}
void Skeleton::WorldTransforms(const Pose& p, std::vector<Vec3>& pos, std::vector<Quat>& rot) const {
    const int n = (int)bones.size();
    pos.assign(n, Vec3()); rot.assign(n, Quat());
    std::vector<char> done(n, 0), busy(n, 0);
    std::vector<int> stack;
    for (int s = 0; s < n; ++s) {
        // resolve ancestors first (iterative, cycle-safe)
        stack.assign(1, s);
        while (!stack.empty()) {
            int i = stack.back();
            if (done[i]) { stack.pop_back(); continue; }
            int par = bones[i].parent;
            bool parentReady = par < 0 || par >= n || done[par] || busy[par];
            if (!parentReady) { busy[i] = 1; stack.push_back(par); continue; }
            auto it = p.find(bones[i].name);
            const BonePose& lp = it == p.end() ? bones[i].bind : it->second;
            if (par >= 0 && par < n && done[par]) {
                pos[i] = pos[par] + rot[par] * lp.position;
                rot[i] = (rot[par] * lp.rotation).Normalized();
            } else { pos[i] = lp.position; rot[i] = lp.rotation; }
            done[i] = 1; busy[i] = 0; stack.pop_back();
        }
    }
}

static Quat FromTo(Vec3 a, Vec3 b) {
    a = Normalize(a); b = Normalize(b);
    float d = Dot(a, b);
    if (d > 0.99999f) return Quat();
    if (d < -0.99999f) {
        Vec3 ax = Cross(a, std::fabs(a.x) < 0.9f ? Vec3(1, 0, 0) : Vec3(0, 1, 0));
        ax = Normalize(ax);
        return Quat(0, ax.x, ax.y, ax.z);
    }
    Vec3 c = Cross(a, b);
    return Quat(1.0f + d, c.x, c.y, c.z).Normalized();
}

bool ApplyTwoBoneIK(const Skeleton& sk, Pose& pose, const std::string& root, const std::string& mid,
                    const std::string& end, const Vec3& target, const Vec3& pole) {
    int r = sk.Find(root), m = sk.Find(mid), e = sk.Find(end);
    if (r < 0 || m < 0 || e < 0 || sk.bones[m].parent != r || sk.bones[e].parent != m) return false;
    std::vector<Vec3> pos; std::vector<Quat> rot;
    sk.WorldTransforms(pose, pos, rot);
    Vec3 nm, ne;
    SolveTwoBoneIK(pos[r], pos[m], pos[e], target, pole, nm, ne);
    Quat d1 = FromTo(pos[m] - pos[r], nm - pos[r]);
    Quat rootRot = (d1 * rot[r]).Normalized();
    Quat d2 = FromTo(d1 * (pos[e] - pos[m]), ne - nm);
    Quat midRot = (d2 * d1 * rot[m]).Normalized();
    int rp = sk.bones[r].parent;
    Quat parentRot = rp >= 0 ? rot[rp] : Quat();
    auto get = [&](int i) { auto it = pose.find(sk.bones[i].name); return it == pose.end() ? sk.bones[i].bind : it->second; };
    BonePose pr = get(r), pm = get(m);
    pr.rotation = (parentRot.Conjugate() * rootRot).Normalized();
    pm.rotation = (rootRot.Conjugate() * midRot).Normalized();
    pose[root] = pr; pose[mid] = pm;
    return true;
}

// ---------------------------------------------------------------- retargeting
namespace {
std::string NormBone(const std::string& n) {
    std::string s = n;
    size_t c = s.find_last_of(':');
    if (c != std::string::npos) s = s.substr(c + 1);
    std::string o;
    for (char ch : s) if (std::isalnum((unsigned char)ch)) o += (char)std::tolower((unsigned char)ch);
    if (o.rfind("mixamorig", 0) == 0) o = o.substr(9);
    return o;
}
}

BoneMap AutoBoneMap(const Skeleton& src, const Skeleton& dst) {
    std::map<std::string, std::string> byNorm;
    for (auto& b : dst.bones) byNorm.emplace(NormBone(b.name), b.name);
    BoneMap m;
    for (auto& b : src.bones) {
        auto it = byNorm.find(NormBone(b.name));
        if (it != byNorm.end()) m[b.name] = it->second;
    }
    return m;
}

Pose RetargetPose(const Pose& src, const Skeleton& srcSk, const Skeleton& dstSk, const BoneMap& map, float posScale) {
    Pose out;
    for (auto& [name, sp] : src) {
        auto mi = map.find(name);
        if (mi == map.end()) continue;
        int di = dstSk.Find(mi->second);
        if (di < 0) continue;
        int si = srcSk.Find(name);
        BonePose sb = si >= 0 ? srcSk.bones[si].bind : BonePose();
        const BonePose& db = dstSk.bones[di].bind;
        BonePose r;
        Quat delta = (sb.rotation.Conjugate() * sp.rotation).Normalized();
        r.rotation = (db.rotation * delta).Normalized();
        r.position = db.position + (sp.position - sb.position) * posScale;
        r.scale = sp.scale;
        out[mi->second] = r;
    }
    return out;
}

// ---------------------------------------------------------------- serialization
namespace {
const char* kInterp[] = {"step", "linear", "smooth"};
const char* kOps[] = {">", "<", "==", "!=", "true", "false"};
Interp ParseInterp(const std::string& s) {
    for (int i = 0; i < 3; ++i) if (s == kInterp[i]) return (Interp)i;
    return Interp::Linear;
}
CondOp ParseOp(const std::string& s) {
    for (int i = 0; i < 6; ++i) if (s == kOps[i]) return (CondOp)i;
    return CondOp::Greater;
}
const Json* Arr(const Json& j, const char* k) {
    auto it = j.find(k);
    return (it != j.end() && it->is_array()) ? &*it : nullptr;
}
}

Json ClipToJson(const AnimClip& c) {
    Json j;
    j["name"] = c.name; j["length"] = c.length; j["loop"] = c.loop; j["rootBone"] = c.rootBone;
    Json tr = Json::array();
    for (auto& t : c.tracks) {
        Json tj; tj["bone"] = t.bone;
        Json ks = Json::array();
        for (auto& k : t.keys) {
            Json kj;
            kj["time"] = k.time; kj["position"] = ToJson(k.position); kj["euler"] = ToJson(k.euler);
            kj["scale"] = ToJson(k.scale); kj["interp"] = kInterp[(int)k.interp];
            ks.push_back(kj);
        }
        tj["keys"] = ks; tr.push_back(tj);
    }
    j["tracks"] = tr;
    Json ev = Json::array();
    for (auto& e : c.events) ev.push_back({{"time", e.time}, {"name", e.name}, {"arg", e.arg}});
    j["events"] = ev;
    return j;
}

AnimClip ClipFromJson(const Json& j) {
    AnimClip c;
    if (!j.is_object()) return c;
    c.name = GetOr<std::string>(j, "name", c.name);
    c.length = std::max(0.01f, GetOr(j, "length", c.length));
    c.loop = GetOr(j, "loop", c.loop);
    c.rootBone = GetOr<std::string>(j, "rootBone", "");
    if (auto* tr = Arr(j, "tracks")) for (auto& tj : *tr) {
        if (!tj.is_object()) continue;
        BoneTrack t; t.bone = GetOr<std::string>(tj, "bone", "");
        if (auto* ks = Arr(tj, "keys")) for (auto& kj : *ks) {
            if (!kj.is_object()) continue;
            Keyframe k;
            k.time = GetOr(kj, "time", 0.0f);
            k.position = GetVec3(kj, "position", Vec3());
            k.euler = GetVec3(kj, "euler", Vec3());
            k.scale = GetVec3(kj, "scale", Vec3(1, 1, 1));
            k.interp = ParseInterp(GetOr<std::string>(kj, "interp", "linear"));
            t.keys.push_back(k);
        }
        c.tracks.push_back(t);
    }
    if (auto* ev = Arr(j, "events")) for (auto& ej : *ev) {
        if (!ej.is_object()) continue;
        c.events.push_back({GetOr(ej, "time", 0.0f), GetOr<std::string>(ej, "name", ""), GetOr<std::string>(ej, "arg", "")});
    }
    c.SortKeys();
    return c;
}

Json LibraryToJson(const AnimLibrary& l) {
    Json j; j["format"] = "strata.animlib"; j["name"] = l.name;
    Json cs = Json::array();
    for (auto& c : l.clips) cs.push_back(ClipToJson(c));
    j["clips"] = cs;
    Json bsj = Json::array();
    for (auto& b : l.blendSpaces) {
        Json s = Json::array();
        for (auto& x : b.samples) s.push_back({{"x", x.x}, {"y", x.y}, {"clip", x.clip}});
        bsj.push_back({{"name", b.name}, {"is2D", b.is2D}, {"paramX", b.paramX}, {"paramY", b.paramY}, {"samples", s}});
    }
    j["blendSpaces"] = bsj;
    Json ms = Json::array();
    for (auto& m : l.machines) {
        Json mj; mj["name"] = m.name; mj["entry"] = m.entry; mj["params"] = m.params;
        Json st = Json::array();
        for (auto& s : m.states) st.push_back({{"name", s.name}, {"clip", s.clip}, {"blendSpace", s.isBlendSpace}, {"speed", s.speed}});
        mj["states"] = st;
        Json tj = Json::array();
        for (auto& t : m.transitions) {
            Json cj = Json::array();
            for (auto& c : t.conditions) cj.push_back({{"param", c.param}, {"op", kOps[(int)c.op]}, {"value", c.value}});
            tj.push_back({{"from", t.from}, {"to", t.to}, {"duration", t.duration}, {"hasExitTime", t.hasExitTime},
                          {"exitTime", t.exitTime}, {"conditions", cj}});
        }
        mj["transitions"] = tj;
        ms.push_back(mj);
    }
    j["machines"] = ms;
    return j;
}

AnimLibrary LibraryFromJson(const Json& j) {
    AnimLibrary l;
    if (!j.is_object()) return l;
    l.name = GetOr<std::string>(j, "name", l.name);
    if (auto* cs = Arr(j, "clips")) for (auto& c : *cs) l.clips.push_back(ClipFromJson(c));
    if (auto* bs = Arr(j, "blendSpaces")) for (auto& bj : *bs) {
        if (!bj.is_object()) continue;
        BlendSpace b;
        b.name = GetOr<std::string>(bj, "name", b.name); b.is2D = GetOr(bj, "is2D", false);
        b.paramX = GetOr<std::string>(bj, "paramX", "x"); b.paramY = GetOr<std::string>(bj, "paramY", "y");
        if (auto* ss = Arr(bj, "samples")) for (auto& sj : *ss)
            if (sj.is_object()) b.samples.push_back({GetOr(sj, "x", 0.0f), GetOr(sj, "y", 0.0f), GetOr<std::string>(sj, "clip", "")});
        l.blendSpaces.push_back(b);
    }
    if (auto* ms = Arr(j, "machines")) for (auto& mj : *ms) {
        if (!mj.is_object()) continue;
        AnimStateMachine m;
        m.name = GetOr<std::string>(mj, "name", m.name); m.entry = GetOr<std::string>(mj, "entry", "");
        auto pi = mj.find("params");
        if (pi != mj.end() && pi->is_object())
            for (auto it = pi->begin(); it != pi->end(); ++it) if (it->is_number()) m.params[it.key()] = it->get<float>();
        if (auto* ss = Arr(mj, "states")) for (auto& sj : *ss) {
            if (!sj.is_object()) continue;
            m.states.push_back({GetOr<std::string>(sj, "name", ""), GetOr<std::string>(sj, "clip", ""),
                                GetOr(sj, "blendSpace", false), GetOr(sj, "speed", 1.0f)});
        }
        if (auto* ts = Arr(mj, "transitions")) for (auto& tj : *ts) {
            if (!tj.is_object()) continue;
            Transition t;
            t.from = GetOr<std::string>(tj, "from", ""); t.to = GetOr<std::string>(tj, "to", "");
            t.duration = GetOr(tj, "duration", 0.2f); t.hasExitTime = GetOr(tj, "hasExitTime", false);
            t.exitTime = GetOr(tj, "exitTime", 0.9f);
            if (auto* cs = Arr(tj, "conditions")) for (auto& cj : *cs)
                if (cj.is_object()) t.conditions.push_back({GetOr<std::string>(cj, "param", ""),
                    ParseOp(GetOr<std::string>(cj, "op", ">")), GetOr(cj, "value", 0.0f)});
            m.transitions.push_back(t);
        }
        l.machines.push_back(m);
    }
    return l;
}

bool SaveAnimLibrary(const std::string& path, const AnimLibrary& l) {
    return fs::WriteText(path, LibraryToJson(l).dump(2));
}
bool LoadAnimLibrary(const std::string& path, AnimLibrary& out) {
    std::string t = fs::ReadText(path);
    if (t.empty()) return false;
    Json j = Json::parse(t, nullptr, false);
    if (j.is_discarded() || !j.is_object() || GetOr<std::string>(j, "format", "") != "strata.animlib") return false;
    out = LibraryFromJson(j);
    return true;
}

// ---------------------------------------------------------------- Animator bridge
AnimClip ClipFromAnimator(const Animator& a, const std::string& name) {
    AnimClip c; c.name = name; c.loop = a.loop;
    BoneTrack t; t.bone = "Transform";
    for (auto& k : a.keys) t.keys.push_back({k.time, k.position, k.euler, k.scale, a.smooth ? Interp::Smooth : Interp::Linear});
    c.tracks.push_back(t);
    c.RecomputeLength();
    return c;
}
void ApplyClipToAnimator(const AnimClip& c, Animator& a) {
    a.loop = c.loop;
    a.keys.clear();
    const BoneTrack* t = c.FindTrack("Transform");
    if (!t) return;
    for (auto& k : t->keys) a.keys.push_back({k.time, k.position, k.euler, k.scale});
    a.smooth = !t->keys.empty() && t->keys.front().interp == Interp::Smooth;
}

} // namespace strata
