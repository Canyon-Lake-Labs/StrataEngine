// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
// Static data for the script editor: API catalog, snippets, templates.
#include "Editor/ScriptTools.h"

namespace strata {

const std::vector<ApiEntry>& LuaApiCatalog() {
    static const std::vector<ApiEntry> t = {
        // Globals / tables
        {"", "Input", "table", "Keyboard and mouse state"},
        {"", "Time", "table", "Frame timing"},
        {"", "Scene", "table", "Find, create and raycast objects"},
        {"", "Nav", "table", "Navigation grid and pathfinding"},
        {"", "Menu", "table", "Main menu builder"},
        {"", "Timer", "table", "Delayed and repeating callbacks"},
        {"", "Game", "table", "Scene loading and quitting"},
        {"", "Save", "table", "Persistent game variables"},
        {"", "Hud", "table", "Immediate-mode HUD drawing"},
        {"", "UI", "table", "Game UI documents (.strataui): load, read and drive widgets"},
        {"", "Audio", "table", "Global audio settings"},
        {"", "Events", "table", "Publish/subscribe between scripts"},
        {"", "logError", "logError(message)", "Write an error to the console"},
        {"", "log", "log(message)", "Write to the console"},
        {"", "print", "print(...)", "Write to the console"},
        // Input
        {"Input", "keyDown", "Input.keyDown(key)", "True while the key is held"},
        {"Input", "keyPressed", "Input.keyPressed(key)", "True on the frame the key goes down"},
        {"Input", "keyReleased", "Input.keyReleased(key)", "True on the frame the key goes up"},
        {"Input", "mouseDown", "Input.mouseDown(button)", "True while the button is held"},
        {"Input", "mousePressed", "Input.mousePressed(button)", "True on the frame the button goes down"},
        {"Input", "mouseReleased", "Input.mouseReleased(button)", "True on the frame the button goes up"},
        {"Input", "mousePosition", "Input.mousePosition()", "Returns x, y"},
        {"Input", "mouseDelta", "Input.mouseDelta()", "Returns dx, dy"},
        {"Input", "scroll", "Input.scroll()", "Scroll wheel delta"},
        {"Input", "axis", "Input.axis(negative, positive)", "-1..1 from two keys"},
        // Time
        {"Time", "delta", "Time.delta()", "Seconds since last frame"},
        {"Time", "elapsed", "Time.elapsed()", "Seconds since play started"},
        // Scene
        {"Scene", "find", "Scene.find(name)", "Find an object by name"},
        {"Scene", "create", "Scene.create(kind)", "Create an object"},
        {"Scene", "raycast", "Scene.raycast(ox,oy,oz, dx,dy,dz [,maxDist])", "Returns object, distance, hitX, hitY, hitZ or nil"},
        {"Scene", "lookRay", "Scene.lookRay()", "Raycast along the primary camera; same results as raycast"},
        {"Scene", "sphereCast", "Scene.sphereCast(ox,oy,oz, dx,dy,dz, radius [,maxDist [,layerMask]])", "Returns object, distance, x,y,z, nx,ny,nz or nil"},
        {"Scene", "overlapSphere", "Scene.overlapSphere(x,y,z, radius [,layerMask])", "Table of objects whose colliders touch the sphere"},
        // Nav
        {"Nav", "build", "Nav.build(minX,minZ, maxX,maxZ [,cell [,floorY [,stepHeight [,agentHeight]]]])", "Rebuild the navigation grid from scene colliders"},
        {"Nav", "path", "Nav.path(fx,fy,fz, tx,ty,tz)", "Table of {x,y,z} points, empty if unreachable"},
        {"Nav", "isBlocked", "Nav.isBlocked(x,y,z)", "True when the cell is blocked"},
        {"Nav", "setBlocked", "Nav.setBlocked(x,y,z, blocked)", "Block or unblock a cell"},
        {"Nav", "smoothPath", "Nav.smoothPath(fx,fy,fz, tx,ty,tz)", "Like path, with straight-line shortcuts removed"},
        {"Nav", "hasLineOfSight", "Nav.hasLineOfSight(ax,az, bx,bz)", "True when the straight segment crosses only free cells"},
        {"Nav", "addRegion", "Nav.addRegion(name, minX,minZ, maxX,maxZ, cost [,blocked])", "Weighted or blocked box region; returns an id"},
        {"Nav", "removeRegion", "Nav.removeRegion(id)", "Remove a region"},
        {"Nav", "addObstacle", "Nav.addObstacle(minX,minZ, maxX,maxZ)", "Dynamic obstacle; returns an id"},
        {"Nav", "removeObstacle", "Nav.removeObstacle(id)", "Remove a dynamic obstacle"},
        // Events
        {"Events", "on", "Events.on(name, fn)", "Subscribe; returns a handler id"},
        {"Events", "off", "Events.off(id)", "Remove a handler by id"},
        {"Events", "emit", "Events.emit(name, ...)", "Call every handler; returns how many ran"},
        // UI
        {"UI", "load", "UI.load(path)", "Load a .strataui document; returns true, or false, error"},
        {"UI", "setText", "UI.setText(id, text)", "Set a text, button, or input widget's text"},
        {"UI", "getText", "UI.getText(id)", "Widget text, or nil"},
        {"UI", "setValue", "UI.setValue(id, v)", "Set a slider or progress bar value"},
        {"UI", "getValue", "UI.getValue(id)", "Slider or progress bar value, or nil"},
        {"UI", "setChecked", "UI.setChecked(id, bool)", "Set a checkbox"},
        {"UI", "isChecked", "UI.isChecked(id)", "Checkbox state, or nil"},
        {"UI", "setVisible", "UI.setVisible(id, bool)", "Show or hide a widget"},
        {"UI", "isVisible", "UI.isVisible(id)", "True when the widget is visible"},
        {"UI", "setItems", "UI.setItems(id, {\"a\",\"b\"})", "Set dropdown or list items"},
        {"UI", "setSelected", "UI.setSelected(id, index)", "Select a dropdown or list item (1-based)"},
        {"UI", "play", "UI.play(animation)", "Play a named UI animation"},
        {"UI", "fire", "UI.fire(id [, event])", "Run a widget's event bindings as if the user did it"},
        {"UI", "pointerOver", "UI.pointerOver()", "True when the pointer is over a UI widget"},
        // Menu
        {"Menu", "setDefault", "Menu.setDefault(...)", "Reset to the default menu"},
        {"Menu", "setTitle", "Menu.setTitle(text)", "Menu title"},
        {"Menu", "setSubtitle", "Menu.setSubtitle(text)", "Menu subtitle"},
        {"Menu", "clear", "Menu.clear()", "Remove all buttons"},
        {"Menu", "addButton", "Menu.addButton(label, action [, argument])", "Add a menu button"},
        // Timer
        {"Timer", "after", "Timer.after(seconds, fn)", "Run fn once; returns an id"},
        {"Timer", "every", "Timer.every(seconds, fn)", "Run fn repeatedly; returns an id"},
        {"Timer", "cancel", "Timer.cancel(id)", "Cancel a timer"},
        // Game / Save / Hud / Audio
        {"Game", "loadScene", "Game.loadScene(path)", "Switch scene"},
        {"Game", "quit", "Game.quit()", "Quit the game"},
        {"Save", "set", "Save.set(key, value)", "Store a persistent variable"},
        {"Save", "get", "Save.get(key)", "Read a persistent variable"},
        {"Save", "has", "Save.has(key)", "True when the key exists"},
        {"Hud", "text", "Hud.text(x, y, text [, size, r,g,b,a])", "Draw text"},
        {"Hud", "rect", "Hud.rect(x, y, w, h [, r,g,b,a])", "Draw a rectangle"},
        {"Hud", "bar", "Hud.bar(x, y, w, h, fraction)", "Draw a progress bar"},
        {"Hud", "width", "Hud.width()", "HUD width in pixels"},
        {"Hud", "height", "Hud.height()", "HUD height in pixels"},
        {"Audio", "setMasterVolume", "Audio.setMasterVolume(v)", "Master volume 0..1"},
        // Object methods (self / other)
        {"object", "getName", "obj:getName()", "Object name"},
        {"object", "getPosition", "obj:getPosition()", "Returns x, y, z"},
        {"object", "setPosition", "obj:setPosition(x, y, z)", "Set local position"},
        {"object", "getWorldPosition", "obj:getWorldPosition()", "Returns x, y, z"},
        {"object", "getRotation", "obj:getRotation()", "Euler degrees"},
        {"object", "setRotation", "obj:setRotation(x, y, z)", "Euler degrees"},
        {"object", "getScale", "obj:getScale()", "Returns x, y, z"},
        {"object", "setScale", "obj:setScale(x, y, z)", "Set scale"},
        {"object", "forward", "obj:forward()", "Forward vector"},
        {"object", "translate", "obj:translate(x, y, z)", "Move relative"},
        {"object", "rotateX", "obj:rotateX(deg)", "Rotate about X"},
        {"object", "rotateY", "obj:rotateY(deg)", "Rotate about Y"},
        {"object", "rotateZ", "obj:rotateZ(deg)", "Rotate about Z"},
        {"object", "setActive", "obj:setActive(bool)", "Enable or disable"},
        {"object", "isActive", "obj:isActive()", "Enabled state"},
        {"object", "destroy", "obj:destroy()", "Destroy at end of frame"},
        {"object", "getParent", "obj:getParent()", "Parent object or nil"},
        {"object", "getVelocity", "obj:getVelocity()", "Rigidbody velocity"},
        {"object", "setVelocity", "obj:setVelocity(x, y, z)", "Rigidbody velocity"},
        {"object", "addVelocity", "obj:addVelocity(x, y, z)", "Add to velocity"},
        {"object", "addImpulse", "obj:addImpulse(x, y, z)", "Apply impulse"},
        {"object", "addForce", "obj:addForce(x, y, z)", "Apply force"},
        {"object", "getAngularVelocity", "obj:getAngularVelocity()", "Rigidbody spin"},
        {"object", "setAngularVelocity", "obj:setAngularVelocity(x, y, z)", "Rigidbody spin"},
        {"object", "getMass", "obj:getMass()", "Rigidbody mass"},
        {"object", "setMass", "obj:setMass(m)", "Rigidbody mass"},
        {"object", "setVolume", "obj:setVolume(v)", "Audio source volume"},
        {"object", "getVolume", "obj:getVolume()", "Audio source volume"},
        {"object", "setPitch", "obj:setPitch(p)", "Audio source pitch"},
        {"object", "getPitch", "obj:getPitch()", "Audio source pitch"},
        {"object", "playAudio", "obj:playAudio()", "Play the audio source"},
        {"object", "stopAudio", "obj:stopAudio()", "Stop the audio source"},
        {"object", "emit", "obj:emit()", "Start particle emission"},
        {"object", "stopEmit", "obj:stopEmit()", "Stop particle emission"},
        {"object", "playAnimation", "obj:playAnimation(name)", "Play an animation"},
        {"object", "stopAnimation", "obj:stopAnimation()", "Stop animation"},
        {"object", "isAnimating", "obj:isAnimating()", "True while animating"},
    };
    return t;
}

const std::vector<Snippet>& LuaSnippets() {
    static const std::vector<Snippet> t = {
        {"func", "Function", "function name(args)\n    \nend"},
        {"for", "Numeric for", "for i = 1, 10 do\n    \nend"},
        {"forp", "Pairs loop", "for k, v in pairs(t) do\n    \nend"},
        {"fori", "Ipairs loop", "for i, v in ipairs(t) do\n    \nend"},
        {"if", "If block", "if cond then\n    \nend"},
        {"ife", "If/else", "if cond then\n    \nelse\n    \nend"},
        {"while", "While loop", "while cond do\n    \nend"},
        {"init", "init hook", "function init(self)\n    \nend"},
        {"update", "update hook", "function update(self, dt)\n    \nend"},
        {"collide", "onCollision hook", "function onCollision(self, other)\n    \nend"},
        {"timer", "Timer.after", "Timer.after(1.0, function()\n    \nend)"},
        {"key", "Key press check", "if Input.keyPressed(\"space\") then\n    \nend"},
    };
    return t;
}

const std::vector<ScriptTemplate>& LuaTemplates() {
    static const std::vector<ScriptTemplate> t = {
        {"empty", "Empty script", "function init(self)\nend\n\nfunction update(self, dt)\nend\n"},
        {"spinner", "Spinner", "local speed = 90\n\nfunction update(self, dt)\n    self:rotateY(speed * dt)\nend\n"},
        {"trigger", "Collision handler",
         "function init(self)\n    log(self:getName() .. \" ready\")\nend\n\nfunction onCollision(self, other)\n    log(self:getName() .. \" hit \" .. other:getName())\nend\n"},
        {"mover", "Keyboard mover",
         "local speed = 4\n\nfunction update(self, dt)\n    local x = Input.axis(\"a\", \"d\")\n    local z = Input.axis(\"s\", \"w\")\n    self:translate(x * speed * dt, 0, -z * speed * dt)\nend\n"},
    };
    return t;
}

} // namespace strata
