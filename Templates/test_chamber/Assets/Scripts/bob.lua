-- bob.lua : moves the object up and down with a sine wave (kinematic motion).
local t = 0
local baseY
local amplitude = 0.5
local rate = 2.0

function init(self)
  local _, y = self:getPosition()
  baseY = y
end

function update(self, dt)
  t = t + dt
  local x, _, z = self:getPosition()
  self:setPosition(x, baseY + math.sin(t * rate) * amplitude, z)
end
