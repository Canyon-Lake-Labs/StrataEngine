// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Character controller debug view, shared by the editor Game View and StrataPlayer.
// World gizmos (capsule, ground probe, contacts, ground normal, wish direction,
// velocity) go through SceneRenderer::AddLine; the text readout is drawn into an
// ImGui draw list. Shown for controllers with showDebug, or for all when `all` is set.
#pragma once

struct ImDrawList;

namespace strata {

class Scene;
class SceneRenderer;

namespace ControllerDebug {

// Queues the gizmo lines for the next SceneRenderer::Render.
void QueueLines(const Scene& scene, SceneRenderer& renderer, bool all);

// Draws the readout panel with its top-left corner at (x, y) in screen pixels.
// frameDt is the real frame time in seconds.
void DrawReadout(const Scene& scene, ImDrawList* dl, float x, float y, float frameDt, bool all);

} // namespace ControllerDebug
} // namespace strata
