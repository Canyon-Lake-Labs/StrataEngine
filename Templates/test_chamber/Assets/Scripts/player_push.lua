-- player_push.lua : WASD / arrow keys push a dynamic rigidbody, Space jumps.
local force = 6.0
local camera

function init(self)
  camera = Scene.find("Main Camera")
  log("Use WASD to push " .. self:getName() .. ", Space to jump")
end

function update(self, dt)
  -- Match the camera/view yaw and keep the body upright. The camera is a child of
  -- the player, so forward() is the authoritative world view direction.
  local yawDeg = select(2, self:getRotation())
  local fx, fy, fz = 0, 0, 0
  if camera then fx, fy, fz = camera:forward() end
  if math.abs(fx) + math.abs(fz) > 1e-5 then
    yawDeg = math.deg(math.atan2(-fx, -fz))
  end
  self:setRotation(0, yawDeg, 0)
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
