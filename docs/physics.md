# Physics and Navigation

## Physics queries (`Engine/Physics/PhysicsTools.h`)
- `RaycastMasked`, `SphereCast`, `BoxCast`, `OverlapSphere`: filter by layer mask, skip triggers unless asked, optional ignore object.
- Lua: `Scene.raycast`, `Scene.sphereCast(ox,oy,oz, dx,dy,dz, radius [,maxDist [,layerMask]])`, `Scene.overlapSphere(x,y,z, radius [,layerMask])`.
- Material presets, `PhysicsInterpolator` (fixed-step blend) and `CollectPhysicsDebugLines` (View > Physics Debug).
- The character controller (`CharacterMotor`) gathers colliders filtered by its `collisionMask` and each object's layer.
- Not done: interpolator is not wired into the renderer; no layer-matrix or joint editor UI.

## Navigation (`Engine/AI/Navigation.h`)
- Grid baked from scene colliders; A* with per-cell cost.
- Regions (cost or blocked) and dynamic obstacles are layered over the baked grid and can be removed without losing base blocks.
- `HasLineOfSight`, `SmoothPath`, `BuildMesh` (merged free rectangles), `PathCost`.
- Lua: `Nav.build/path/smoothPath/hasLineOfSight/addRegion/removeRegion/addObstacle/removeObstacle/isBlocked/setBlocked`.
- Editor: View > Navigation bakes a preview grid and draws grid, blocked cells, regions, mesh rects and the test path in the viewport. The Lua runtime grid is separate from the editor preview grid.
