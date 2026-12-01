-- player_push.lua : WASD / arrow keys push a dynamic rigidbody, Space jumps.
local force = 6.0

function init(self)
  log("Use WASD to push " .. self:getName() .. ", Space to jump")
end

function update(self, dt)
  -- Stay upright: the body only yaws, whatever the scene or physics did to x/z.
  local _, bodyYaw = self:getRotation()
  self:setRotation(0, bodyYaw, 0)
  local dx, dz = 0, 0
  if Input.keyDown("w") or Input.keyDown("up") then dz = dz - 1 end
  if Input.keyDown("s") or Input.keyDown("down") then dz = dz + 1 end
  if Input.keyDown("a") or Input.keyDown("left") then dx = dx - 1 end
  if Input.keyDown("d") or Input.keyDown("right") then dx = dx + 1 end
  if dx ~= 0 or dz ~= 0 then
    self:addVelocity(dx * force * dt, 0, dz * force * dt)
  end
  if Input.keyPressed("space") then
    local vx, vy, vz = self:getVelocity()
    if math.abs(vy) < 0.1 then self:setVelocity(vx, 5, vz) end
  end
end

function onCollision(self, other)
  log(self:getName() .. " touched " .. other:getName())
end
