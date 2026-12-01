-- fps_camera.lua : attach the camera to the player and look with the mouse.
local player

function init(self)
  player = Scene.find("Player")
end

function update(self, dt)
  if not player then return end
  local dx, dy = Input.mouseDelta()
  local rx = self:getRotation()
  local pitch = rx - dy * 0.12
  if pitch < -80 then pitch = -80 end
  if pitch > 80 then pitch = 80 end
  self:setRotation(pitch, 0, 0)
  -- The body yaws only (never roll/pitch); the camera owns local pitch.
  local _, py = player:getRotation()
  if dx ~= 0 then py = py - dx * 0.12 end
  player:setRotation(0, py, 0)
end
