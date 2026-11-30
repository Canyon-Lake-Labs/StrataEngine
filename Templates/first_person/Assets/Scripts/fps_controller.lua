-- fps_controller.lua : simple first-person prototype movement.
local speed = 5.0

function update(self, dt)
  local dx, dz = 0, 0
  if Input.keyDown("w") then dz = dz - 1 end
  if Input.keyDown("s") then dz = dz + 1 end
  if Input.keyDown("a") then dx = dx - 1 end
  if Input.keyDown("d") then dx = dx + 1 end
  if Input.keyDown("left") then self:setRotation(0, (select(2, self:getRotation())) + 90 * dt, 0) end
  if Input.keyDown("right") then self:setRotation(0, (select(2, self:getRotation())) - 90 * dt, 0) end
  if dx ~= 0 or dz ~= 0 then
    local x, y, z = self:getPosition()
    local yaw = math.rad(select(2, self:getRotation()))
    local sx = dx * math.cos(yaw) - dz * math.sin(yaw)
    local sz = dx * math.sin(yaw) + dz * math.cos(yaw)
    self:setPosition(x + sx * speed * dt, y, z + sz * speed * dt)
  end
end
