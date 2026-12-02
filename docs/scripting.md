# Scripting

Attach a **Script** component to an object. The component accepts `.lua` and `.gd`/`.gds` files. The editor can create, edit and check both from the Project Browser and Inspector.

## Callbacks

Lua callbacks are `init(self)`, `update(self, dt)` and `onCollision(self, other)`.

GDScript uses Godot-style names:

- `_ready()` → `init`
- `_process(delta)` and `_physics_process(delta)` → `update`
- signal/input methods are ordinary statements

Example `.gd` script:

```gdscript
extends Node

@export var speed: float = 45.0

func _ready():
    print("Ready: " + self.get_name())

func _process(delta):
    self.rotate_y(speed * delta)

func _physics_process(delta):
    pass
```

The GDScript frontend is a source translator to the engine's Lua runtime. It supports the common game-facing subset:

- `func`, `_ready`, `_process`, `_physics_process`
- top-level/exported variables and local callback variables
- `if` / `elif` / `else`, `for i in range(...)`, `while`
- `self.method()` calls, `get_node("Name")`, `$Name`
- `Input.is_key_pressed`, `Input.is_action_pressed`, `Input.get_axis`, `KEY_*`
- `print`, string `+`, `delta`, `randf`, `PI`/`TAU`
- `queue_free`, `str`

It is not a full GDScript VM. Signals, `await`, `match`, classes, typed arrays/dictionaries, `Vector2`/`Vector3` values and scene-tree paths beyond a single node name are not supported yet. Use Lua if you need a construct the translator rejects.

## Object methods

`getName`, `get/setPosition`, `getWorldPosition`, `get/setRotation`, `get/setScale`, `forward`, `translate`, `rotateX/Y/Z`, `setActive`, `isActive`, `destroy`, `get/set/addVelocity`, `playAudio`, `stopAudio`, `get/setVolume`, `get/setPitch`, `addImpulse`, `addForce`, `get/setAngularVelocity`, `getMass`, `getParent`.

The snake_case aliases `get_name`, `get_position`, `set_position`, `get_rotation`, `set_rotation`, `get_scale`, `set_scale`, `get_velocity`, `set_velocity`, `add_velocity`, `rotate_x/y/z`, `set_active`, `is_active`, `play_audio`, `stop_audio` are available for the GDScript subset.

## Globals

`print`, `log`, `logError`; `Input.keyDown/keyPressed/mouseDown/mouseDelta/axis`; `Time.delta/elapsed`; `Scene.find/create/raycast`.

Additional globals:

- `Timer.after(sec, fn)`, `Timer.every(sec, fn)` return an id; `Timer.cancel(id)`. A callback that errors is cancelled.
- `Game.loadScene(path)` and `Game.quit()` (handled by the player/editor after the frame).
- `Save.set(key, value)`, `Save.get(key [, default])`, `Save.has(key)` hold nil/bool/number/string values and are stored in `.strsave` files, so they survive save/load and Lua resets.
- `Hud.text(x, y, str, size, r, g, b, a)`, `Hud.rect(x, y, w, h, r, g, b, a)`, `Hud.bar(x, y, w, h, frac, r, g, b, a)`, `Hud.width()`, `Hud.height()`; draw from `onUpdate`, the queue is rebuilt every frame.
- `Audio.setMasterVolume(v)`.
- `Scene.lookRay([maxDist])` raycasts from the primary camera; `Scene.raycast` returns the hit object, distance and hit point.

Entity I/O objects with **Interactable** enabled fire their `OnUse` outputs when the player presses E while looking at them within **Use Range**.

Menu scripts can build a custom menu from code:

```lua
Menu.setDefault(false)
Menu.setTitle("MY GAME")
Menu.clear()
Menu.addButton("Resume", "resume")
Menu.addButton("Quit", "quit")
```

`Menu.setSubtitle`, `Menu.setDefault`, `Menu.clear` and `Menu.addButton(label, action [, argument])` are available. Actions are `resume`, `quit`, `restart`, `load_scene` and `run_script`.

Destroyed objects raise a Lua error when used. Scripts reload on the next Play. The script editor's **Check GDScript** button only runs the translator; Lua syntax errors are reported when Play starts.

## Effects, animation and navigation
- `obj:emit(count)` / `obj:stopEmit()` control a ParticleEmitter on the object.
- `obj:playAnimation()` / `obj:stopAnimation()` / `obj:isAnimating()` control an Animator.
- `Nav.build(floorY, stepHeight, agentHeight)` rasterizes static colliders into a grid; `Nav.path(from, to)` returns waypoints (A*), `Nav.isBlocked(pos)` and `Nav.setBlocked(pos, bool)` query/edit cells.

## Events

`Events` is a publish/subscribe bus between scripts. It lives in the Lua state, so handlers are cleared when play stops.

```lua
local id = Events.on("coin", function(value) score = score + value end)
Events.emit("coin", 5)   -- calls every handler in subscription order, returns how many ran
Events.off(id)
```

A handler that raises an error is logged with `logError` and does not stop the others.

## C++ extensions and native gameplay modules

Status: investigated, not implemented. Findings:

- The runtime already has native components (for example `CharacterController`), so the most reliable way to add native gameplay today is to add a component in the engine source and rebuild. This is what the character controller does.
- A loadable module (`.so` / `.dll`) would need a stable C ABI. Engine types such as `Scene` and `GameObject` use C++20 `std::` types in their layouts, so a module must be built with the same compiler and standard library as the engine. That makes a C++ ABI plugin fragile across the Windows and Linux releases.
- Recommended design: a small C interface (`strata_module.h`) with a version number, `strata_module_init(host)` and `strata_module_update(dt)`, where the host passes a function table (find object, get/set transform, raise event). The same table would be exposed to Lua so native modules and scripts talk through `Events`.
- Not safe to hot reload: unloading a module that registered components leaves dangling component factories. Modules would load at project open only.
- Web build: dynamic loading is not available in the WebAssembly editor, so modules would be native-only.

This is recorded as a roadmap item rather than shipped, because the module interface should be settled before games depend on it.
