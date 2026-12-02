# Animation workspace

Open **View → Animation**. The logic lives in `Engine/Animation/AnimationTools.*` (no ImGui, unit-tested); the window is `Engine/Editor/EditorAnimation.cpp`.

## What it does
- **Timeline:** per-bone tracks, keyframes (add at playhead, drag to move, delete), Step/Linear/Smooth interpolation, scrubber, play/pause/stop, loop, speed.
- **Events:** named events with an argument on the clip; fired events are shown in the preview log.
- **Root motion:** set a root bone on a clip; `RootMotionDelta` and `StripRootMotion` split motion from the pose.
- **Blending:** `BlendPoses`, 1D/2D blend spaces (`BlendSpaceWeights`).
- **State machines:** states (clip or blend space), parameters, transitions with conditions, crossfade, exit time, `*` any-state. The Live Preview runs the real `AnimMachineRuntime`.
- **IK:** `SolveTwoBoneIK` / `ApplyTwoBoneIK` with a pole vector.
- **Retargeting:** `AutoBoneMap` (name normalisation) + `RetargetPose`.
- **Libraries:** `.animlib` JSON via `SaveAnimLibrary` / `LoadAnimLibrary`.
- **Animator bridge:** *Import From Selected Animator* / *Apply To Selected Animator* convert to and from the existing `Animator` component (single "Transform" track).

## Limits
- Skeletal animation is pose-level on name-keyed bones; it is not wired to mesh skinning.
- IK and retargeting have no editor panel; they are library functions covered by unit tests.
- Blend-space states produce no events or root motion.
- The window is build-checked only on the build machine (no display); test it on a real machine.
