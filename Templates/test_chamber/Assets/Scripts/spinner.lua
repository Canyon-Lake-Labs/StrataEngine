-- spinner.lua : rotates the object around Y at `speed` degrees per second.
local speed = 45

function init(self)
  log("spinner ready on " .. self:getName())
end

function update(self, dt)
  local rx, ry, rz = self:getRotation()
  self:setRotation(rx, ry + speed * dt, rz)
end
