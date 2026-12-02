// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Animation logic (no GL, no ImGui): clips and tracks, pose sampling and blending, events,
// root motion, blend spaces, state machines, two-bone IK, retargeting and libraries.
#pragma once

#include "Core/Json.h"
#include "Core/Math.h"
#include <map>
#include <string>
#include <vector>

namespace strata {

enum class Interp { Step, Linear, Smooth };

struct Keyframe {
    float time = 0;
    Vec3 position, euler, scale{1, 1, 1};
    Interp interp = Interp::Linear;     // how to move from this key to the next
};
struct BoneTrack { std::string bone; std::vector<Keyframe> keys; };   // keys sorted by time
struct AnimEvent { float time = 0; std::string name, arg; };

struct AnimClip {
    std::string name = "Clip";
    float length = 1.0f;
    bool loop = true;
    std::string rootBone;               // root motion source, empty = none
    std::vector<BoneTrack> tracks;
    std::vector<AnimEvent> events;      // sorted by time
    BoneTrack* FindTrack(const std::string& bone);
    const BoneTrack* FindTrack(const std::string& bone) const;
    void SortKeys();
    void RecomputeLength();             // length = last key / event time (min 0.01)
};

struct BonePose { Vec3 position; Quat rotation; Vec3 scale{1, 1, 1}; };
using Pose = std::map<std::string, BonePose>;

BonePose SampleTrack(const BoneTrack& t, float time);
// `time` is clamped to [0,length] (looping is the caller's job, see WrapTime).
Pose SampleClip(const AnimClip& c, float time);
float WrapTime(const AnimClip& c, float t);
// Bones present in only one pose are copied through. w=0 -> a, w=1 -> b.
Pose BlendPoses(const Pose& a, const Pose& b, float w);

// Events with time in (t0, t1]; when looping and t1 < t0 the playhead wrapped.
std::vector<AnimEvent> CollectEvents(const AnimClip& c, float t0, float t1);

// Root bone translation gained between t0 and t1 (handles one loop wrap).
Vec3 RootMotionDelta(const AnimClip& c, float t0, float t1);
// Removes the root bone's horizontal translation from the pose (so it can be applied to the object instead).
void StripRootMotion(Pose& p, const std::string& rootBone);

// --- Blend spaces: returns (sample index, weight) pairs summing to 1.
struct BlendSample { float x = 0, y = 0; std::string clip; };
struct BlendSpace {
    std::string name = "BlendSpace";
    bool is2D = false;
    std::string paramX = "x", paramY = "y";     // state machine parameters that drive it
    std::vector<BlendSample> samples;
};
std::vector<std::pair<int, float>> BlendSpaceWeights(const BlendSpace& bs, float x, float y = 0);

// --- State machine
enum class CondOp { Greater, Less, Equal, NotEqual, True, False };
struct Condition { std::string param; CondOp op = CondOp::Greater; float value = 0; };
struct Transition {
    std::string from, to;               // from == "*" matches any state
    std::vector<Condition> conditions;
    float duration = 0.2f;              // crossfade seconds
    bool hasExitTime = false;
    float exitTime = 0.9f;              // normalized 0..1
};
struct AnimState {
    std::string name;
    std::string clip;                   // clip name, or blend space name when isBlendSpace
    bool isBlendSpace = false;
    float speed = 1.0f;
};
struct AnimStateMachine {
    std::string name = "Machine";
    std::string entry;
    std::vector<AnimState> states;
    std::vector<Transition> transitions;
    std::map<std::string, float> params;       // bools are 0/1
    const AnimState* FindState(const std::string& n) const;
};

struct AnimLibrary {
    std::string name = "Library";
    std::vector<AnimClip> clips;
    std::vector<BlendSpace> blendSpaces;
    std::vector<AnimStateMachine> machines;
    const AnimClip* FindClip(const std::string& n) const;
    const BlendSpace* FindBlendSpace(const std::string& n) const;
};

bool EvaluateCondition(const Condition& c, const std::map<std::string, float>& params);

// Runtime for one machine. Update advances time, fires transitions and crossfades.
class AnimMachineRuntime {
public:
    AnimMachineRuntime(const AnimLibrary* lib, const AnimStateMachine* m);
    void SetParam(const std::string& n, float v) { params[n] = v; }
    float Param(const std::string& n) const { auto i = params.find(n); return i == params.end() ? 0.0f : i->second; }
    void Update(float dt);
    Pose CurrentPose() const;

    std::string current, previous;
    float time = 0, prevTime = 0;       // seconds inside each state
    float fade = 1.0f;                  // 0..1 crossfade progress (1 = fully in `current`)
    float fadeDuration = 0;
    std::vector<AnimEvent> firedEvents; // events fired by the last Update
    Vec3 rootDelta;                     // root motion produced by the last Update
    std::map<std::string, float> params;
private:
    const AnimLibrary* lib; const AnimStateMachine* m;
    Pose StatePose(const std::string& state, float t) const;
    void Enter(const std::string& state, float fadeSeconds);
    float StateLength(const std::string& state) const;
};

// --- IK
// Solves a two-bone chain (root-mid-end) toward `target`; `pole` bends the mid joint.
// Returns the new mid and end positions (root stays put). Unreachable targets stretch straight.
void SolveTwoBoneIK(const Vec3& root, const Vec3& mid, const Vec3& end, const Vec3& target, const Vec3& pole,
                    Vec3& newMid, Vec3& newEnd);

struct Skeleton {
    struct Bone { std::string name; int parent = -1; BonePose bind; };
    std::vector<Bone> bones;
    int Find(const std::string& n) const;
    // World position and rotation of every bone for the given pose (missing bones use bind).
    void WorldTransforms(const Pose& p, std::vector<Vec3>& pos, std::vector<Quat>& rot) const;
    Pose BindPose() const;
};
// Rotates the chain's bones in `pose` so the end bone reaches the target. Returns false for bad bone names.
bool ApplyTwoBoneIK(const Skeleton& sk, Pose& pose, const std::string& root, const std::string& mid,
                    const std::string& end, const Vec3& target, const Vec3& pole);

// --- Retargeting
using BoneMap = std::map<std::string, std::string>;     // source bone -> target bone
// Matches bones by name ignoring case, "mixamorig:"-style prefixes and separators.
BoneMap AutoBoneMap(const Skeleton& src, const Skeleton& dst);
// Rotations are transferred as a delta from each skeleton's bind pose; translations are scaled
// by `posScale` (typically target height / source height).
Pose RetargetPose(const Pose& src, const Skeleton& srcSk, const Skeleton& dstSk, const BoneMap& map, float posScale = 1.0f);

// --- Serialization (.stranim = a library)
Json ClipToJson(const AnimClip& c);
AnimClip ClipFromJson(const Json& j);
Json LibraryToJson(const AnimLibrary& l);
AnimLibrary LibraryFromJson(const Json& j);
bool SaveAnimLibrary(const std::string& path, const AnimLibrary& l);
bool LoadAnimLibrary(const std::string& path, AnimLibrary& out);

// Bridge to the existing transform Animator component (one track named "Transform").
class Animator;
AnimClip ClipFromAnimator(const Animator& a, const std::string& name);
void ApplyClipToAnimator(const AnimClip& c, Animator& a);

} // namespace strata
