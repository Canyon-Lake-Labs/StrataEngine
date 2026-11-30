# Lua scripting
Attach a Script component pointing at a `.lua` file. Optional callbacks: `init(self)`, `update(self, dt)`, `onCollision(self, other)`.

Object methods: getName, get/setPosition, getWorldPosition, get/setRotation, get/setScale, forward, translate, setActive, isActive, destroy, get/set/addVelocity, playAudio, stopAudio.

Globals: `print`, `log`, `logError`; `Input.keyDown/keyPressed/mouseDown/mouseDelta` (key names are case-insensitive); `Time.delta/elapsed`; `Scene.find/create/raycast`.
Destroyed objects raise a Lua error when used. Scripts reload on the next Play.
