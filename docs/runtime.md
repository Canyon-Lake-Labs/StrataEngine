# Runtime
`Runtime::Update` advances physics at a fixed step (default 1/60 s), runs script `update`, dispatches collision callbacks, and flushes deferred destroys. `StrataPlayer` uses the same Runtime without the editor: it renders the scene's primary camera, or a fallback camera if none exists. Esc quits.
