-- third_person_camera.lua : follows the Player from behind.
local target
local distance = 7.0
local height = 3.0

function init(self)
  target = Scene.find("Player")
end

function update(self, dt)
  if not target then return end
  local x, y, z = target:getWorldPosition()
  self:setPosition(x, y + height, z + distance)
  self:setRotation(-16, 0, 0)
end
